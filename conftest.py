# Repo-root conftest: makes the pinned oracle submodule importable for pytest runs.
# The oracle lives in vendor/stream-of-consonance (pinned submodule, see README).
import os
import sys

_VENDOR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "vendor", "stream-of-consonance")
if _VENDOR not in sys.path:
    sys.path.insert(0, _VENDOR)
