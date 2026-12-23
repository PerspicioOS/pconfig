#!/bin/sh
# O programa que roda como administrador só pode aceitar 0, 1 ou 7
for bad in "" 2 07 "1 " "-1" "../x" '1";x'; do
    "$1" "$bad" 2>/dev/null; [ $? -eq 2 ] || { echo "aceitou '$bad'"; exit 1; }
done
"$1" 2>/dev/null; [ $? -eq 2 ] || exit 1
"$1" 1 2 2>/dev/null; [ $? -eq 2 ] || exit 1
[ "$(id -u)" -eq 0 ] || { "$1" 1 2>/dev/null; [ $? -eq 1 ] || exit 1; }
