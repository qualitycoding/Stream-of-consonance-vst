#!/bin/sh
# Fails if any frozen test file was modified. Run from the repo root before pytest.
# The manifest's own line endings are tolerated (Windows checkouts may add CR).
set -e
tr -d '\r' < tests/FROZEN.sha256 | sha256sum -c -
