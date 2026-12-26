#!/bin/zsh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
exec /usr/bin/python3 -B "${0:A:h}/play.py" "$@" --version 7 --monorail-hd
