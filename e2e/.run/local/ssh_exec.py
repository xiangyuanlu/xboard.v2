#!/usr/bin/env python3
"""Thin paramiko wrapper for this session.

Why:
  Windows OpenSSH does not expose non-interactive password auth; paramiko is
  the only zero-new-dependency way to script SSH + SFTP against the remote
  box. Connection parameters are hard-coded by design — this helper is meant
  to live in `e2e/.run/local/` as a single-session throwaway, not as a
  long-lived utility.
"""

from __future__ import annotations

import argparse
import os
import posixpath
import stat
import sys
from pathlib import Path

import paramiko

HOST = "192.168.3.175"
PORT = 22
USER = "root"
PASSWORD = "xbrother@123"
CONNECT_TIMEOUT = 15


def connect() -> paramiko.SSHClient:
    client = paramiko.SSHClient()
    client.set_missing_host_key_policy(paramiko.AutoAddPolicy())
    client.connect(
        HOST,
        port=PORT,
        username=USER,
        password=PASSWORD,
        timeout=CONNECT_TIMEOUT,
        allow_agent=False,
        look_for_keys=False,
    )
    return client


def run(client: paramiko.SSHClient, cmd: str, *, timeout: float | None = 60.0) -> int:
    # Force UTF-8 stdout/stderr so Chinese bytes coming from the remote host
    # don't blow up Windows' default GBK code page mid-stream. Also reconfigure
    # with errors="replace" to keep streaming even on lone invalid bytes.
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
        sys.stderr.reconfigure(encoding="utf-8", errors="replace")
    except Exception:
        pass
    stdin, stdout, stderr = client.exec_command(cmd, timeout=timeout)
    stdin.close()
    buf = stdout.channel.makefile("rb")
    while True:
        chunk = buf.readline()
        if not chunk:
            break
        sys.stdout.write(chunk.decode("utf-8", "replace"))
    err = stderr.read().decode("utf-8", "replace")
    if err:
        sys.stderr.write(err)
    rc = stdout.channel.recv_exit_status()
    sys.stdout.flush()
    sys.stderr.flush()
    return rc


def put(client: paramiko.SSHClient, local: str, remote: str) -> None:
    sftp = client.open_sftp()
    try:
        ensure_remote_dir(sftp, posixpath.dirname(remote))
        sftp.put(local, remote)
    finally:
        sftp.close()


def put_dir(client: paramiko.SSHClient, local: str, remote: str) -> None:
    sftp = client.open_sftp()
    try:
        base = Path(local).resolve()
        for p in base.rglob("*"):
            rel = p.relative_to(base).as_posix()
            dst = posixpath.join(remote, rel)
            if p.is_dir():
                ensure_remote_dir(sftp, dst)
            else:
                ensure_remote_dir(sftp, posixpath.dirname(dst))
                sftp.put(str(p), dst)
    finally:
        sftp.close()


def get(client: paramiko.SSHClient, remote: str, local: str) -> None:
    Path(local).parent.mkdir(parents=True, exist_ok=True)
    sftp = client.open_sftp()
    try:
        sftp.get(remote, local)
    finally:
        sftp.close()


def get_dir(client: paramiko.SSHClient, remote: str, local: str) -> None:
    sftp = client.open_sftp()
    try:
        _get_dir(sftp, remote, local)
    finally:
        sftp.close()


def _get_dir(sftp, remote: str, local: str) -> None:
    Path(local).mkdir(parents=True, exist_ok=True)
    for entry in sftp.listdir_attr(remote):
        rpath = posixpath.join(remote, entry.filename)
        lpath = os.path.join(local, entry.filename)
        if stat.S_ISDIR(entry.st_mode):
            _get_dir(sftp, rpath, lpath)
        else:
            sftp.get(rpath, lpath)


def ensure_remote_dir(sftp, remote: str) -> None:
    if not remote or remote == "/":
        return
    parts = remote.split("/")
    cur = ""
    for p in parts:
        if not p:
            cur = "/"
            continue
        cur = posixpath.join(cur, p) if cur else p
        try:
            sftp.stat(cur)
        except FileNotFoundError:
            sftp.mkdir(cur)


def main() -> int:
    parser = argparse.ArgumentParser()
    sub = parser.add_subparsers(dest="cmd", required=True)

    p_run = sub.add_parser("run", help="execute a shell command on the remote")
    p_run.add_argument("--timeout", type=float, default=300.0)
    p_run.add_argument("command", nargs=argparse.REMAINDER)

    p_runfile = sub.add_parser("run-file", help="upload then execute a local shell script")
    p_runfile.add_argument("local_script")
    p_runfile.add_argument("--timeout", type=float, default=600.0)
    p_runfile.add_argument("--remote", default="/tmp/e2e-runfile.sh")

    p_put = sub.add_parser("put", help="upload a single file")
    p_put.add_argument("local")
    p_put.add_argument("remote")

    p_put_dir = sub.add_parser("put-dir", help="upload a directory recursively")
    p_put_dir.add_argument("local")
    p_put_dir.add_argument("remote")

    p_get = sub.add_parser("get", help="download a single file")
    p_get.add_argument("remote")
    p_get.add_argument("local")

    p_get_dir = sub.add_parser("get-dir", help="download a directory recursively")
    p_get_dir.add_argument("remote")
    p_get_dir.add_argument("local")

    args = parser.parse_args()
    client = connect()
    try:
        if args.cmd == "run":
            return run(client, " ".join(args.command), timeout=args.timeout)
        if args.cmd == "run-file":
            # Read locally then rewrite via SFTP with LF endings — avoids the
            # Windows-CRLF-into-bash trap that stops `set -e` and here-docs
            # from working on the remote.
            body = Path(args.local_script).read_bytes().replace(b"\r\n", b"\n")
            sftp = client.open_sftp()
            try:
                ensure_remote_dir(sftp, posixpath.dirname(args.remote))
                with sftp.open(args.remote, "wb") as fh:
                    fh.write(body)
            finally:
                sftp.close()
            return run(client, f"bash {args.remote}", timeout=args.timeout)
        if args.cmd == "put":
            put(client, args.local, args.remote)
            return 0
        if args.cmd == "put-dir":
            put_dir(client, args.local, args.remote)
            return 0
        if args.cmd == "get":
            get(client, args.remote, args.local)
            return 0
        if args.cmd == "get-dir":
            get_dir(client, args.remote, args.local)
            return 0
    finally:
        client.close()
    return 2


if __name__ == "__main__":
    sys.exit(main())
