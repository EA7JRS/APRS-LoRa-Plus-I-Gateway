#!/usr/bin/env bash
# Copyright (C) 2026 Manuel - EA7JRS
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Copia lo comun de EA7JRS/aprs-core: el lector APRS (lib/aprs_core), las reglas de configuracion (lib/aprs_gate/aprs_rules.*)
# y sus vectores (tools/tests/vectors). No se editan aqui: se cambian alli y se vuelven a copiar. lib/aprs_core/src/ax25.h
# es el mismo que el del tracker y no se toca.
# Uso: tools/sync_aprs_core.sh <checkout de aprs-core>
set -euo pipefail
SRC=${1:?uso: tools/sync_aprs_core.sh <checkout de aprs-core>}
RAIZ=$(cd "$(dirname "$0")/.." && pwd)
[ -f "$SRC/src/aprs_fmt.c" ] || { echo "no encuentro $SRC/src/aprs_fmt.c"; exit 1; }
cp "$SRC"/src/{aprs_fmt.c,aprs_fmt.h,aprs_symnames.h,mini.h} "$RAIZ/lib/aprs_core/src/"
cp "$SRC"/src/{aprs_rules.c,aprs_rules.h} "$RAIZ/lib/aprs_gate/"
cp "$SRC"/vectors/{aprs.tsv,locator.csv,rules.tsv} "$RAIZ/tools/tests/vectors/"
rev=$(git -C "$SRC" rev-parse --short HEAD 2>/dev/null || echo "?")
printf 'Copia de EA7JRS/aprs-core, commit %s, con tools/sync_aprs_core.sh. No editar aqui (salvo src/ax25.h, el mismo que el del tracker).\nEl lector de tramas include/aprs_rx.h y src/aprs_rx.cpp es el mismo archivo que el del tracker APRS LoRa+.\n' "$rev" > "$RAIZ/lib/aprs_core/ORIGEN.txt"
echo "aprs-core copiado ($rev)"
