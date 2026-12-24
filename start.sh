#!/bin/sh
cd "$(dirname "$0")" || exit 1
if [ "$(uname)" = "Darwin" ]; then open CybType.html; else xdg-open CybType.html; fi
