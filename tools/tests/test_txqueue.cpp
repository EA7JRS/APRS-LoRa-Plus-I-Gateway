/* Copyright (C) 2026 Manuel - EA7JRS
 * This file is part of APRS LoRa+ iGate. Licensed under the GNU General Public License, version 3 or later.
 *
 * Pruebas en PC de la cola de emision:
 *   g++ -std=c++17 -Wall -Wextra -Werror -Ilib/aprs_gate tools/tests/test_txqueue.cpp lib/aprs_gate/tx_queue.cpp -o /tmp/test_txqueue && /tmp/test_txqueue
 */
#include "tx_queue.h"
#include <stdio.h>
using namespace AprsGate;

static int fails = 0, total = 0;
static void ok(const char* what, bool cond) { total++; if (!cond) { fails++; printf("FAIL %s\n", what); } }
static void eq(const char* what, const std::string& got, const std::string& want) {
    total++;
    if (got != want) { fails++; printf("FAIL %s\n   got : %s\n   want: %s\n", what, got.c_str(), want.c_str()); }
}
static std::string next(TxQueue& q, uint32_t now) { TxItem it; return q.pop(now, it) ? it.packet : std::string("-"); }

int main() {
    // --- que es un mensaje
    ok("message",            txIsMessage("EA7JRS-10>APLJRG,WIDE1-1::EA7KDU-7 :hola{12"));
    ok("ack",                txIsMessage("EA7JRS-10>APLJRG::EA7KDU-7 :ack12"));
    ok("third-party message",txIsMessage("EA7JRS-10>APLJRG,WIDE1-1:}EA1AAA>APRS,TCPIP,EA7JRS-10*::EA7KDU-7 :hi"));
    ok("position is not",   !txIsMessage("EA7KDU-7>APLJRT,EA7JRS-10*:!3632.11N/00617.40W["));
    ok("third-party posit", !txIsMessage("EA7JRS-10>APLJRG:}EA1AAA>APRS,TCPIP,EA7JRS-10*:!3632.11N/00617.40W["));
    ok("short not message", !txIsMessage("A>B::EA7"));
    ok("no colon",          !txIsMessage("EA7KDU>APLJRT"));
    ok("status not message",!txIsMessage("EA7JRS-10>APLJRG:>APRS LoRa+ iGate"));

    // --- orden: mensajes, resto, balizas; FIFO dentro de cada prioridad
    {
        TxQueue q;
        q.push("B>APLJRG:!beacon", TX_BEACON, 0);
        q.push("D1>APLJRT,X*:!d1", TX_DIGI, 1);
        q.push("D2>APLJRT,X*:!d2", TX_DIGI, 2);
        q.push("M>APLJRG::EA7KDU-7 :ack1", TX_OTHER, 3);
        eq("first the message",  next(q, 10), "M>APLJRG::EA7KDU-7 :ack1");
        eq("then digi in order", next(q, 10), "D1>APLJRT,X*:!d1");
        eq("second digi",        next(q, 10), "D2>APLJRT,X*:!d2");
        eq("beacon last",        next(q, 10), "B>APLJRG:!beacon");
        eq("empty",              next(q, 10), "-");
        ok("high water", q.highWater() == 4);
    }

    // --- caducidad
    {
        TxQueue q;
        q.push("D>APLJRT,X*:!old", TX_DIGI, 1000);
        q.push("O>APLJRG:>other", TX_OTHER, 1000);
        q.push("B>APLJRG:!beacon", TX_BEACON, 1000);
        eq("digi expired after 30 s, other still there", next(q, 1000 + 30001), "O>APLJRG:>other");
        ok("one expired", q.droppedExpired() == 1);
        eq("beacon survives 2 min", next(q, 1000 + 130000), "B>APLJRG:!beacon");
        q.push("D>APLJRT,X*:!fresh", TX_DIGI, 200000);
        eq("fresh digi goes out", next(q, 200000 + 29999), "D>APLJRT,X*:!fresh");
        q.push("B>APLJRG:!b2", TX_BEACON, 300000);
        eq("beacon expires after 10 min", next(q, 300000 + 600001), "-");
    }

    // --- millis() da la vuelta
    {
        TxQueue q;
        q.push("D>APLJRT,X*:!wrap", TX_DIGI, 0xFFFFF000u);
        eq("wrap: still valid", next(q, 0x00000100u), "D>APLJRT,X*:!wrap");
    }

    // --- cola llena
    {
        TxQueue::Limits l; l.maxItems = 3;
        TxQueue q(l);
        q.push("B1>APLJRG:!b1", TX_BEACON, 0);
        q.push("D1>APLJRT,X*:!d1", TX_DIGI, 1);
        q.push("D2>APLJRT,X*:!d2", TX_DIGI, 2);
        ok("digi pushes out the beacon", q.push("D3>APLJRT,X*:!d3", TX_DIGI, 3));
        ok("size kept", q.size() == 3);
        ok("message pushes out the oldest digi", q.push("M>APLJRG::EA7KDU-7 :hi", TX_OTHER, 4));
        ok("beacon does not get in", !q.push("B2>APLJRG:!b2", TX_BEACON, 5));
        ok("full counter", q.droppedFull() == 3);
        eq("message first", next(q, 6), "M>APLJRG::EA7KDU-7 :hi");
        eq("d2 (d1 was dropped)", next(q, 6), "D2>APLJRT,X*:!d2");
        eq("d3", next(q, 6), "D3>APLJRT,X*:!d3");
        eq("nothing else", next(q, 6), "-");

        TxQueue q2(l);
        q2.push("D1>APLJRT,X*:!d1", TX_DIGI, 0);
        q2.push("D2>APLJRT,X*:!d2", TX_DIGI, 1);
        q2.push("D3>APLJRT,X*:!d3", TX_DIGI, 2);
        ok("same priority: newest replaces oldest", q2.push("D4>APLJRT,X*:!d4", TX_DIGI, 3));
        eq("oldest gone", next(q2, 4), "D2>APLJRT,X*:!d2");

        TxQueue q3(l);
        q3.push("D1>APLJRT,X*:!d1", TX_DIGI, 0);
        q3.push("D2>APLJRT,X*:!d2", TX_DIGI, 1);
        q3.push("D3>APLJRT,X*:!d3", TX_DIGI, 2);
        ok("expired make room before dropping", q3.push("D4>APLJRT,X*:!d4", TX_DIGI, 40000));
        ok("no full drop then", q3.droppedFull() == 0 && q3.droppedExpired() == 3);
    }

    // --- entradas raras
    {
        TxQueue q;
        ok("empty packet refused", !q.push("", TX_OTHER, 0));
        TxQueue::Limits l; l.maxItems = 0;
        TxQueue z(l);
        ok("zero capacity refuses", !z.push("A>B:x", TX_OTHER, 0));
    }

    printf("%d checks, %d failed\n", total, fails);
    return fails ? 1 : 0;
}
