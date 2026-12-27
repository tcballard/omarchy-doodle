"""User-initiated PNG snapshots through the local Taildrop CLI."""

import asyncio
import base64
import ipaddress
import re
import secrets
import tempfile
from pathlib import Path


async def cli(*args):
    process = await asyncio.create_subprocess_exec(
        "tailscale",
        "file",
        "cp",
        *args,
        stdin=asyncio.subprocess.DEVNULL,
        stdout=asyncio.subprocess.PIPE,
        stderr=asyncio.subprocess.DEVNULL,
    )
    try:
        out, _ = await asyncio.wait_for(
            process.communicate(), 8 if args == ("--targets",) else 60
        )
        if process.returncode:
            raise OSError
        return out.decode("utf8", "replace")
    finally:
        if process.returncode is None:
            try:
                process.kill()
            except ProcessLookupError:
                pass
            await process.wait()


def targets(raw):
    result = {}
    for line in raw.splitlines():
        fields = line.strip().split("\t")
        if (
            len(fields) != 2
            or not fields[1].isprintable()
            or not 0 < len(fields[1]) <= 128
        ):
            continue
        try:
            ip = ipaddress.ip_address(fields[0])
        except ValueError:
            continue
        if ip in ipaddress.ip_network("100.64.0.0/10") or ip in ipaddress.ip_network(
            "fd7a:115c:a1e0::/48"
        ):
            result[str(ip)] = fields[1]
    return result


async def handle(board, client, d):
    def reply(**fields):
        board.send(client, dict(op="taildrop", **fields))

    try:
        peers = targets(await cli("--targets"))
        if d["op"] == "targets":
            client.targets = peers
            reply(peers=peers)
            return
        ip = d["ip"]
        if ip not in peers or peers[ip] != client.targets.get(ip):
            reply(error="Device unavailable or changed. Refresh the list.")
            return
        if board.serial != d["rev"] or board.active:
            reply(error="Board changed. Review the image and send again.")
            return
        png = base64.b64decode(d["png"], validate=True)
        if not png.startswith(
            b"\x89PNG\r\n\x1a\n\x00\x00\x00\rIHDR\x00\x00\x06@\x00\x00\x03\xe8"
        ):
            raise ValueError
        name = re.sub("[^a-zA-Z0-9_-]+", "-", board.doc["name"]).strip("-_") or "Board"
        filename = f"{name}-{secrets.token_hex(4)}.png"
        with tempfile.TemporaryDirectory(prefix="whiteboard-") as folder:
            path = Path(folder) / filename
            path.write_bytes(png)
            await cli(str(path), ("[" + ip + "]" if ":" in ip else ip) + ":")
        reply(sent=peers[ip], filename=filename)
    except FileNotFoundError:
        reply(error="Install Tailscale on this device to use Taildrop.")
    except (TimeoutError, OSError):
        reply(error="Taildrop unavailable. Check both devices and the receiving inbox.")
    except (TypeError, KeyError, ValueError):
        reply(error="Could not prepare the picture. Try again.")
