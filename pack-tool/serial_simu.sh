#!/bin/bash

socat -d -d pty,raw,echo=0,link=/dev/ttyV0 pty,raw,echo=0,link=/dev/ttyV1 &
socat -d -d pty,raw,echo=0,link=/dev/ttyV2 pty,raw,echo=0,link=/dev/ttyV3 &
