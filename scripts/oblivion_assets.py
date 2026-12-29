"""List official resource paths with the M11 VFS rules and count lock."""
import hashlib
import json
import subprocess

from oblivion_coverage import MANIFEST, compat

M11 = MANIFEST.parent / 'oblivion_m11_asset_counts.json'


def fingerprint(paths):
    return 'sha256:' + hashlib.sha256('\n'.join(sorted(paths)).encode()).hexdigest()


def resources(data, bsatool):
    expected = json.loads(M11.read_text())['expected']
    paths, archives, loose = set(), {}, set()
    for bsa in compat.discover_files(data, {'.bsa'}):
        listing = subprocess.check_output([bsatool, 'list', bsa]).decode('utf-8', errors='replace')
        entries = {compat.normalize_vfs_path(s) for s in listing.splitlines()
                   if s.strip() and not s.startswith('BSA archive')}
        paths.update(entries)
        archives[bsa.name] = dict(size=bsa.stat().st_size, paths=fingerprint(entries), entries=len(entries))
    for path in data.rglob('*'):
        if path.is_file() and path.suffix.casefold() not in {'.bsa', '.esm', '.esp'}:
            loose.add(compat.normalize_vfs_path(path.relative_to(data).as_posix()))
    paths.update(loose)
    inventory = compat._m11_actor_inventory(paths)
    if (len(archives) != expected['archive_count'] or len(paths) != expected['vfs_entry_count']
            or {k: len(v) for k, v in inventory.items()} != expected['inventory_counts']
            or fingerprint(p for values in inventory.values() for p in values) != expected['inventory_fingerprint']):
        raise ValueError('resource inventory differs from M11 official data')
    return paths, inventory, dict(archives=archives, loose=len(loose), paths=len(paths),
                                 vfs_sha256=fingerprint(paths), bsatool_sha256=compat.sha256(bsatool))
