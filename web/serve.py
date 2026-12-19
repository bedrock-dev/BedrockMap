"""Serve the Qt wasm build with the headers required by pthreads."""

import argparse
import os
from functools import partial
from http import HTTPStatus
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path


class Handler(SimpleHTTPRequestHandler):
    def send_head(self):
        path = self.translate_path(self.path)
        accepted = {}
        for entry in self.headers.get("Accept-Encoding", "").split(","):
            encoding, *parameters = entry.strip().lower().split(";")
            quality = 1.0
            for parameter in parameters:
                key, _, value = parameter.strip().partition("=")
                if key == "q":
                    try:
                        quality = float(value)
                    except ValueError:
                        quality = 0.0
            accepted[encoding] = quality

        variants = [
            (encoding, path + suffix)
            for encoding, suffix in (("br", ".br"), ("gzip", ".gz"))
            if accepted.get(encoding, accepted.get("*", 0.0)) > 0 and os.path.isfile(path + suffix)
        ]
        if not variants:
            return super().send_head()
        encoding, compressed = max(variants, key=lambda entry: accepted.get(entry[0], accepted.get("*", 0.0)))
        file = open(compressed, "rb")
        try:
            stat = os.fstat(file.fileno())
            etag = f'"{encoding}-{stat.st_mtime_ns:x}-{stat.st_size:x}"'
            if self.headers.get("If-None-Match") == etag:
                self.send_response(HTTPStatus.NOT_MODIFIED)
                self.send_header("ETag", etag)
                self.end_headers()
                file.close()
                return None
            self.send_response(HTTPStatus.OK)
            self.send_header("Content-Type", self.guess_type(path))
            self.send_header("Content-Encoding", encoding)
            self.send_header("Content-Length", str(stat.st_size))
            self.send_header("ETag", etag)
            self.send_header("Last-Modified", self.date_time_string(stat.st_mtime))
            self.end_headers()
            return file
        except BaseException:
            file.close()
            raise

    def end_headers(self):
        self.send_header("Cross-Origin-Opener-Policy", "same-origin")
        self.send_header("Cross-Origin-Embedder-Policy", "require-corp")
        self.send_header("Vary", "Accept-Encoding")
        # Release names are reused when rebuilding. Revalidate cached assets
        # instead of forcing a full download or serving an outdated binary.
        self.send_header("Cache-Control", "no-cache")
        super().end_headers()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=8002)
    parser.add_argument("--directory", type=Path, default=Path(__file__).resolve().parent)
    args = parser.parse_args()
    directory = args.directory.resolve()
    if not all((directory / name).is_file() for name in ("index.html", "BedrockMap.js", "BedrockMap.wasm", "qtloader.js")):
        parser.error("Build first: ./scripts/build_wasm.ps1, then run serve.py from the dist output.")
    with ThreadingHTTPServer(("127.0.0.1", args.port), partial(Handler, directory=str(directory))) as server:
        print(f"BedrockMap: http://127.0.0.1:{args.port}/", flush=True)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass


if __name__ == "__main__":
    main()
