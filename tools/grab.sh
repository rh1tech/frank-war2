#!/bin/bash
# frank-war2 — Warcraft II (PlayStation version) for the FRANK M2 (RP2350)
# https://github.com/rh1tech/frank-war2
#
# Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>, https://rh1.tech
#
# This program is free software: you can redistribute it and/or modify it
# under the terms of the GNU General Public License as published by the Free
# Software Foundation, either version 3 of the License, or (at your option)
# any later version. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
# file for details.
#
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Grab one frame from the HDMI capture card ("USB Video", 640x480@30).
# Usage: tools/grab.sh [out.png]
OUT=${1:-/tmp/frank-war2-grab.png}
ffmpeg -hide_banner -loglevel error -y -f avfoundation -pixel_format uyvy422 -framerate 30 -video_size 640x480 \
       -i "USB Video" -ss 0.5 -frames:v 1 "$OUT" && echo "$OUT"
