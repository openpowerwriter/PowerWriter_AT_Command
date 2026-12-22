#!/usr/bin/env python3
"""Mirror a GitHub release and its assets to Gitee.

Gitee Go only provides Linux build images, so Windows and macOS binaries are
built on GitHub. This script copies the published release metadata and the
platform ZIP files to the matching Gitee release.

The Gitee access token is read from GITEE_TOKEN. When the token is not set the
script exits successfully and leaves the GitHub release unchanged, so a fork or
a repository without Gitee credentials can still publish GitHub releases.
"""

from __future__ import annotations

import argparse
import glob
import hashlib
import json
import os
import sys
import tempfile
import threading
import urllib.error
import urllib.parse
import urllib.request
import uuid
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from typing import Optional

DEFAULT_API = "https://gitee.com/api/v5"
DEFAULT_OWNER = "openpowerwriter"
DEFAULT_REPO = "PowerWriter_AT_Command"
REQUEST_TIMEOUT = 300
# Gitee free repositories cap a single release asset at 100 MB. Split large
# platform ZIPs into smaller parts so the upload stays below the cap and does
# not stall. 45 MB leaves margin for multipart overhead.
GITEE_ASSET_PART_SIZE = 45 * 1024 * 1024
# Gitee uploads from GitHub's overseas runners can be slow. The default is
# intentionally generous; override it with GITEE_UPLOAD_TIMEOUT when needed.
UPLOAD_TIMEOUT = int(os.environ.get("GITEE_UPLOAD_TIMEOUT", "3600"))


class GiteeError(RuntimeError):
    """A Gitee API call failed."""

    def __init__(self, message: str, status: Optional[int] = None) -> None:
        super().__init__(message)
        self.status = status


def log(message: str) -> None:
    print(message, flush=True)


def _safe_url(url: str) -> str:
    """Return a URL without its query string so tokens never reach the log."""
    parts = urllib.parse.urlsplit(url)
    return urllib.parse.urlunsplit(
        (parts.scheme, parts.netloc, parts.path, "", "")
    )


def _http(
    method: str,
    url: str,
    data: Optional[bytes] = None,
    headers: Optional[dict[str, str]] = None,
    timeout: int = REQUEST_TIMEOUT,
) -> tuple[int, bytes]:
    request_headers = {
        "User-Agent": "PowerWriter-Release-Sync",
        "Accept": "application/json",
    }
    request_headers.update(headers or {})
    request = urllib.request.Request(
        url, data=data, headers=request_headers, method=method
    )
    try:
        with urllib.request.urlopen(request, timeout=timeout) as response:
            return response.status, response.read()
    except urllib.error.HTTPError as exc:
        body = exc.read()
        text = body[:2000].decode("utf-8", "replace")
        raise GiteeError(
            "%s %s failed: HTTP %d: %s"
            % (method, _safe_url(url), exc.code, text),
            exc.code,
        ) from None


def _json(body: bytes, context: str):
    if not body:
        return None
    try:
        return json.loads(body.decode("utf-8"))
    except ValueError:
        raise GiteeError("%s: invalid JSON response" % context) from None


def _repository_url(api: str, owner: str, repo: str) -> str:
    return "%s/repos/%s/%s" % (
        api.rstrip("/"),
        urllib.parse.quote(owner, safe=""),
        urllib.parse.quote(repo, safe=""),
    )


def _get_json(url: str, token: str, context: str):
    separator = "&" if "?" in url else "?"
    full_url = url + separator + urllib.parse.urlencode({"access_token": token})
    status, body = _http("GET", full_url, headers={"Accept": "application/json"})
    return _json(body, context)


def _form_json(
    method: str, url: str, token: str, fields: dict[str, str], context: str
):
    data = dict(fields)
    data["access_token"] = token
    encoded = urllib.parse.urlencode(data).encode("utf-8")
    status, body = _http(
        method,
        url,
        encoded,
        {
            "Accept": "application/json",
            "Content-Type": "application/x-www-form-urlencoded",
        },
    )
    return _json(body, context)


def _multipart_body(fields: dict[str, str], file_path: Path):
    boundary = "----PowerWriterAT" + uuid.uuid4().hex
    chunks = []
    for name, value in fields.items():
        chunks.append(("--%s\r\n" % boundary).encode("utf-8"))
        chunks.append(
            ('Content-Disposition: form-data; name="%s"\r\n\r\n' % name).encode(
                "utf-8"
            )
        )
        chunks.append(str(value).encode("utf-8"))
        chunks.append(b"\r\n")
    chunks.append(("--%s\r\n" % boundary).encode("utf-8"))
    chunks.append(
        (
            'Content-Disposition: form-data; name="file"; filename="%s"\r\n'
            % file_path.name
        ).encode("utf-8")
    )
    chunks.append(b"Content-Type: application/octet-stream\r\n\r\n")
    chunks.append(file_path.read_bytes())
    chunks.append(b"\r\n")
    chunks.append(("--%s--\r\n" % boundary).encode("utf-8"))
    return b"".join(chunks), boundary


def _get_release(api: str, owner: str, repo: str, tag: str, token: str):
    url = "%s/releases/tags/%s" % (
        _repository_url(api, owner, repo),
        urllib.parse.quote(tag, safe=""),
    )
    try:
        return _get_json(url, token, "get release")
    except GiteeError as exc:
        if exc.status == 404:
            return None
        raise


def _list_assets(
    api: str, owner: str, repo: str, release_id: int, token: str
) -> list[dict]:
    base = "%s/releases/%d/attach_files" % (
        _repository_url(api, owner, repo),
        release_id,
    )
    assets = []
    page = 1
    while True:
        url = "%s?per_page=100&page=%d" % (base, page)
        items = _get_json(url, token, "list release assets") or []
        assets.extend(items)
        if len(items) < 100:
            return assets
        page += 1


def _list_releases(api: str, owner: str, repo: str, token: str) -> list[dict]:
    base = "%s/releases" % _repository_url(api, owner, repo)
    releases = []
    page = 1
    while True:
        url = "%s?per_page=100&page=%d" % (base, page)
        items = _get_json(url, token, "list releases") or []
        releases.extend(items)
        if len(items) < 100:
            return releases
        page += 1


def _delete_release(
    api: str, owner: str, repo: str, release_id: int, token: str
) -> None:
    url = "%s/releases/%d" % (_repository_url(api, owner, repo), release_id)
    separator = "&" if "?" in url else "?"
    full_url = url + separator + urllib.parse.urlencode({"access_token": token})
    _http("DELETE", full_url, headers={"Accept": "application/json"})


def _purge_old_releases(
    api: str, owner: str, repo: str, keep_tag: str, token: str
) -> None:
    """Delete all Gitee releases other than keep_tag and their attachments."""

    deleted = 0
    for release in _list_releases(api, owner, repo, token):
        tag = release.get("tag_name")
        if tag == keep_tag:
            continue
        release_id = release.get("id")
        if release_id is None:
            continue
        for item in _list_assets(api, owner, repo, int(release_id), token):
            asset_id = item.get("id")
            if asset_id is None:
                continue
            _delete_asset(
                api, owner, repo, int(release_id), int(asset_id), token
            )
        _delete_release(api, owner, repo, int(release_id), token)
        log("Deleted Gitee release %s (id=%d)." % (tag, release_id))
        deleted += 1
    log("Purged %d old Gitee release(s)." % deleted)


def _purge_existing_assets(
    api: str, owner: str, repo: str, token: str
) -> None:
    """Delete all existing release attachments to free Gitee quota."""

    deleted = 0
    for release in _list_releases(api, owner, repo, token):
        release_id = release.get("id")
        if release_id is None:
            continue
        tag = release.get("tag_name") or release_id
        for item in _list_assets(api, owner, repo, int(release_id), token):
            asset_id = item.get("id")
            if asset_id is None:
                continue
            _delete_asset(api, owner, repo, int(release_id), int(asset_id), token)
            log(
                "Deleted Gitee asset %s from release %s."
                % (item.get("name"), tag)
            )
            deleted += 1
    log("Purged %d existing Gitee release asset(s)." % deleted)


def _delete_asset(
    api: str,
    owner: str,
    repo: str,
    release_id: int,
    asset_id: int,
    token: str,
) -> None:
    url = "%s/releases/%d/attach_files/%d" % (
        _repository_url(api, owner, repo),
        release_id,
        asset_id,
    )
    separator = "&" if "?" in url else "?"
    full_url = url + separator + urllib.parse.urlencode({"access_token": token})
    _http("DELETE", full_url, headers={"Accept": "application/json"})


def _upload_asset(
    api: str,
    owner: str,
    repo: str,
    release_id: int,
    file_path: Path,
    token: str,
) -> dict:
    body, boundary = _multipart_body({"access_token": token}, file_path)
    url = "%s/releases/%d/attach_files" % (
        _repository_url(api, owner, repo),
        release_id,
    )
    status, response = _http(
        "POST",
        url,
        body,
        {
            "Accept": "application/json",
            "Content-Type": "multipart/form-data; boundary=%s" % boundary,
        },
        timeout=UPLOAD_TIMEOUT,
    )
    result = _json(response, "upload release asset")
    if not isinstance(result, dict):
        raise GiteeError("upload release asset: unexpected response")
    return result


def _release_fields(
    tag: str, name: str, body: str, prerelease: bool
) -> dict[str, str]:
    return {
        "tag_name": tag,
        "name": name,
        "body": body,
        "prerelease": "true" if prerelease else "false",
    }


def _load_event(path: Optional[str]) -> dict:
    if not path:
        return {}
    try:
        with open(path, "r", encoding="utf-8") as handle:
            return json.load(handle)
    except (OSError, ValueError) as exc:
        raise SystemExit("cannot read event payload %s: %s" % (path, exc))


def _asset_files(patterns: list[str]) -> list[Path]:
    files: list[Path] = []
    seen: set[str] = set()
    for pattern in patterns:
        for match in glob.glob(pattern):
            path = Path(match)
            if not path.is_file():
                continue
            key = str(path.resolve())
            if key in seen:
                continue
            seen.add(key)
            files.append(path)
    return files


def _prepare_gitee_assets(assets: list[Path]) -> tuple[list[tuple[Path, str]], bool]:
    """Split oversized assets into Gitee-sized parts.

    Returns (upload path, upload name) pairs plus a flag indicating whether at
    least one asset was split. The original ZIPs are never modified.
    """
    prepared: list[tuple[Path, str]] = []
    split_any = False
    split_records: list[tuple[str, int, int, str]] = []
    for path in assets:
        size = path.stat().st_size
        if size <= GITEE_ASSET_PART_SIZE:
            prepared.append((path, path.name))
            continue
        split_any = True
        digest = hashlib.sha256(path.read_bytes()).hexdigest()
        part_dir = Path(tempfile.mkdtemp(prefix=path.name + ".gitee-parts-"))
        with open(path, "rb") as source:
            index = 0
            while True:
                chunk = source.read(GITEE_ASSET_PART_SIZE)
                if not chunk:
                    break
                part = part_dir / ("%s.part-%02d" % (path.name, index))
                part.write_bytes(chunk)
                prepared.append((part, part.name))
                index += 1
        split_records.append((path.name, size, index, digest))
    if split_any:
        note_dir = Path(tempfile.mkdtemp(prefix="gitee-parts-readme-"))
        note = note_dir / "GITEE_PARTS_README.txt"
        lines = [
            "Gitee caps a single release asset at 100 MB.",
            "The platform ZIPs are split into parts; reassemble before use.",
            "",
        ]
        for full_name, size, count, digest in split_records:
            lines.append("%s: %d bytes, %d parts" % (full_name, size, count))
            lines.append("  Linux/macOS: cat %s.part-* > %s" % (full_name, full_name))
            windows_parts = "+".join(
                "%s.part-%02d" % (full_name, index) for index in range(count)
            )
            lines.append("  Windows cmd: copy /b %s %s" % (windows_parts, full_name))
            lines.append("  SHA-256: %s" % digest)
            lines.append("")
        lines.append("Verify the reassembled ZIP hash against the GitHub release.")
        note.write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
        prepared.append((note, note.name))
    prepared.sort(key=lambda item: item[1])
    return prepared, split_any


def _upload_prepared_asset(
    api: str,
    owner: str,
    repo: str,
    release_id: int,
    token: str,
    tag: str,
    path: Path,
    upload_name: str,
    old: Optional[dict],
    replace: bool,
    log_lock: threading.Lock,
) -> None:
    """Upload one prepared asset, replacing an existing one when requested."""

    def emit(message: str) -> None:
        with log_lock:
            log(message)

    if old and not replace:
        emit("Gitee asset %s already exists; skipping." % upload_name)
        return
    if old and old.get("id") is not None:
        _delete_asset(api, owner, repo, release_id, int(old["id"]), token)
        emit("Replaced existing Gitee asset %s." % upload_name)
    emit(
        "Uploading %s (%d bytes) to Gitee release %s..."
        % (upload_name, path.stat().st_size, tag)
    )
    uploaded = _upload_asset(api, owner, repo, release_id, path, token)
    emit(
        "Uploaded %s (%d bytes) to Gitee release %s."
        % (upload_name, path.stat().st_size, tag)
    )
    if uploaded.get("browser_download_url"):
        emit("  %s" % uploaded["browser_download_url"])


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Mirror a GitHub release and its assets to Gitee."
    )
    parser.add_argument(
        "--event",
        default=os.environ.get("GITHUB_EVENT_PATH"),
        help="GitHub event JSON path (default: GITHUB_EVENT_PATH)",
    )
    parser.add_argument("--tag", help="release tag (default: from the event)")
    parser.add_argument("--name", help="release name (default: from the event)")
    parser.add_argument("--body", help="release description (default: from the event)")
    parser.add_argument(
        "--prerelease",
        choices=("true", "false"),
        help="override the prerelease flag",
    )
    parser.add_argument(
        "--target",
        default=os.environ.get("GITEE_TARGET_COMMITISH", "main"),
        help="Gitee target branch or commit for a new tag (default: main)",
    )
    parser.add_argument(
        "--assets",
        nargs="*",
        default=["artifacts/*.zip"],
        help="asset file patterns (default: artifacts/*.zip)",
    )
    parser.add_argument(
        "--api",
        default=os.environ.get("GITEE_API", DEFAULT_API),
        help="Gitee API base URL",
    )
    parser.add_argument(
        "--owner",
        default=os.environ.get("GITEE_OWNER", DEFAULT_OWNER),
        help="Gitee repository owner",
    )
    parser.add_argument(
        "--repo",
        default=os.environ.get("GITEE_REPO", DEFAULT_REPO),
        help="Gitee repository name",
    )
    parser.add_argument(
        "--token",
        default=os.environ.get("GITEE_TOKEN", ""),
        help="Gitee access token (default: GITEE_TOKEN)",
    )
    parser.add_argument(
        "--replace",
        action="store_true",
        help="replace existing Gitee assets with the same name",
    )
    parser.add_argument(
        "--no-release-update",
        action="store_true",
        help="upload assets to an existing Gitee release without patching its metadata",
    )
    parser.add_argument(
        "--dry-run",
        action="store_true",
        help="print the planned operations without calling Gitee",
    )
    parser.add_argument(
        "--jobs",
        type=int,
        default=int(os.environ.get("GITEE_UPLOAD_JOBS", "4")),
        help="parallel asset uploads (default: GITEE_UPLOAD_JOBS or 4)",
    )
    parser.add_argument(
        "--purge-existing",
        action="store_true",
        help="delete existing Gitee release assets across all releases before uploading",
    )
    parser.add_argument(
        "--purge-old-releases",
        action="store_true",
        help="delete Gitee releases other than the target tag before uploading",
    )
    args = parser.parse_args()

    if not args.token:
        log("GITEE_TOKEN is not set; skipping Gitee release sync.")
        return 0

    event = _load_event(args.event)
    release = event.get("release")
    if not isinstance(release, dict):
        # `gh api repos/.../releases/tags/<tag>` returns the release object
        # directly, while a GitHub release event wraps it in "release".
        release = event
    tag = args.tag or release.get("tag_name")
    if not tag:
        parser.error("--tag is required when the event has no release tag")
    name = args.name or release.get("name") or tag
    body = args.body
    if body is None:
        body = release.get("body") or ""
    if args.prerelease is not None:
        prerelease = args.prerelease == "true"
    else:
        prerelease = bool(release.get("prerelease", False))

    assets = _asset_files(args.assets)
    assets.sort(key=lambda path: path.stat().st_size)
    if not assets:
        log("No release assets matched; the Gitee release will have no binaries.")
    prepared, split_any = _prepare_gitee_assets(assets)
    if split_any:
        log(
            "Gitee asset limit is 100 MB; oversized ZIPs were split into "
            "%d part(s) plus GITEE_PARTS_README.txt."
            % sum(1 for _, name in prepared if ".part-" in name)
        )

    if args.dry_run:
        log(
            "Would sync release %s to Gitee %s/%s with %d asset(s)."
            % (tag, args.owner, args.repo, len(prepared))
        )
        for path, name in prepared:
            log("  asset: %s (%d bytes)" % (name, path.stat().st_size))
        return 0

    api = args.api
    token = args.token
    owner = args.owner
    repo = args.repo
    try:
        if args.purge_existing:
            _purge_existing_assets(api, owner, repo, token)
        if args.purge_old_releases:
            _purge_old_releases(api, owner, repo, tag, token)
        existing = _get_release(api, owner, repo, tag, token)
        fields = _release_fields(tag, name, body, prerelease)
        if existing:
            release_id = int(existing["id"])
            if args.no_release_update:
                log("Using existing Gitee release %s (id=%d); metadata unchanged." % (tag, release_id))
            else:
                update_fields = dict(fields)
                update_fields.pop("target_commitish", None)
                _form_json(
                    "PATCH",
                    "%s/releases/%d" % (_repository_url(api, owner, repo), release_id),
                    token,
                    update_fields,
                    "update release",
                )
                log("Updated Gitee release %s (id=%d)." % (tag, release_id))
        else:
            if args.no_release_update:
                raise GiteeError("release %s does not exist; cannot skip metadata update" % tag)
            create_fields = dict(fields)
            create_fields["target_commitish"] = args.target
            created = _form_json(
                "POST",
                "%s/releases" % _repository_url(api, owner, repo),
                token,
                create_fields,
                "create release",
            )
            if not created or "id" not in created:
                raise GiteeError("create release: response has no id")
            release_id = int(created["id"])
            log("Created Gitee release %s (id=%d)." % (tag, release_id))

        current = {item.get("name"): item for item in _list_assets(
            api, owner, repo, release_id, token
        )}
        jobs = max(1, args.jobs)
        log(
            "Uploading %d Gitee asset(s) with %d parallel worker(s)..."
            % (len(prepared), jobs)
        )
        log_lock = threading.Lock()
        failed = False
        with ThreadPoolExecutor(max_workers=jobs) as executor:
            futures = [
                executor.submit(
                    _upload_prepared_asset,
                    api,
                    owner,
                    repo,
                    release_id,
                    token,
                    tag,
                    path,
                    upload_name,
                    current.get(upload_name),
                    args.replace,
                    log_lock,
                )
                for path, upload_name in prepared
            ]
            for future in futures:
                try:
                    future.result()
                except GiteeError as exc:
                    log("ERROR: %s" % exc)
                    failed = True
        if failed:
            return 1
    except GiteeError as exc:
        log("ERROR: %s" % exc)
        return 1

    return 0


if __name__ == "__main__":
    sys.exit(main())
