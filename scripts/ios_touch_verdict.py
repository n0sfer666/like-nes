#!/usr/bin/env python3
"""iOS entry point for the shared landscape touch verdict."""

import sys

from touch_verdict import main

if __name__ == "__main__":
    # UIKit safe insets protect rounded corners too; both landscape sides may be equal.
    sys.exit(main(sys.argv, cutout_swap=False))
