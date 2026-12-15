#!/usr/bin/env python3
# @component apssh_transport-tests
# @purpose   Spusti testovaci server TLS + WebSocket a pod nim zadany testovaci program; porty mu preda v promennych prostredi.
# @depends   -
# @thread    main
"""Pouziti: python run_with_test_server.py <program> [argumenty ...]

Vraci navratovy kod programu. Server bezi ve vlakne tohoto procesu a konci s nim.
"""

import os
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import tls_test_server  # noqa: E402


def main():
    if len(sys.argv) < 2:
        print(__doc__, file=sys.stderr)
        return 2
    ports = tls_test_server.start_in_thread()
    env = dict(os.environ)
    env.update(tls_test_server.environment(ports))
    return subprocess.run(sys.argv[1:], env=env).returncode


if __name__ == "__main__":
    sys.exit(main())
