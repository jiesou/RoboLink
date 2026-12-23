#!/usr/bin/env python3
# Copied together with build.py; only the label differs
import sys

from build import run

sys.exit(run(sys.argv[1] if len(sys.argv) > 1 else "upload"))
