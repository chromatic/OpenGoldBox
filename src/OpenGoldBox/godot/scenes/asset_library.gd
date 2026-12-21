extends RefCounted

const Pack := preload("res://scenes/asset_pack.gd")
const Installer := preload("res://scenes/asset_install.gd")
const URL := "https://github.com/stdarg/OpenGoldBox-Packs/releases/"
const CATALOG := URL + "latest/download/catalog-v1.json"
const MAX_CATALOG := 8388608
const PUBLIC_KEY := """-----BEGIN PUBLIC KEY-----
MIIBojANBgkqhkiG9w0BAQEFAAOCAY8AMIIBigKCAYEAtJFUUmLr/jwvY7xDykG2
1QYtJDW05lHLQO86RyGuxQtRzTFSDRRq61GgSRAtQ869e//Rd69B7vaVxeBdznDb
QoodLLrkGlJtfmFXVQut09TDj/1NUPbAa9wasvLx1Qv+8mTIh4chNH3+zn/Umpjo
eCpT/o+8cWU+SDJmc6ocVIoKct1GQ48oqAawUCHbxkwf1CDghz9BGjMNSEUFh1OZ
OhnEYMH4jK4fOnQ3+CKYesqCWbWMvqOsbpmbo+y7YvJBlzZsXiSqM3UaIX2fEwTH
S1al/xm6DZn9xqltQHIFU2yvF1E/5gvcBiXdZzmbsTpldvdzETQKHDmf579YQO7e
DBBb2zPZn82SiBGZNHOYNPxgbVf5A0r/6Vdn6bAEQf4noJb5MTtBWK5OJDnT1x1T
uL10zbtPWXh1Saqi+sVv/GXNkNFjF3BU/N+Y+qNn/8VS8H7rsREXfdTpbJd93HgT
oKskDbI2wupQ1/wE2Ku5p8AzsJGVZLMVYYnyrV25z1x1AgMBAAE=
-----END PUBLIC KEY-----
"""
var root := ""
var game := ""
var enabled: Array = []
var disabled: Array = []
var packs := {}
var providers := {}
var hidden := []


static func profile(folder: String, title: String, legacy: String) -> Dictionary:
    var path := folder.path_join(title + ".json")
    if not FileAccess.file_exists(path):
        return {"enabled": [legacy] if legacy else [], "disabled": []}
    var data := Pack.read_dict(path)
    var seen := {}
    for field in ["enabled", "disabled"]:
        if not data.get(field) is Array:
            return {}
        for item in data[field]:
            if not item is String or not item.is_absolute_path() or seen.has(item):
                return {}
            seen[item] = true
    return data


func select(folder: String, title: String, legacy: String) -> bool:
    game = title
    root = folder
    var state := profile(root, game, legacy)
    enabled = state.get("enabled", [])
    disabled = state.get("disabled", [])
    packs.clear()
    for path in enabled + disabled:
        var pack := Pack.local(path, game)
        if not pack:
            pack = {"folder": path, "name": path.get_file(), "groups": {}, "missing": true}
        packs[path] = pack
    _index()
    return not state.is_empty()


func _index() -> void:
    providers.clear()
    for path in enabled:
        for key in packs[path].groups:
            if not providers.has(key):
                providers[key] = []
            providers[key].append(path)


func find_id(id: String) -> String:
    for path in packs:
        if packs[path].get("id") == id:
            return path
    return ""


func _commit(on: Array, off: Array) -> bool:
    var path := root.path_join(game + ".json")
    if not Pack.save(path, JSON.stringify({"enabled": on, "disabled": off}).to_utf8_buffer()):
        return false
    enabled = on
    disabled = off
    return true


# Whether the game made this folder by installing a ZIP. It never deletes any
# other folder: a pack added as a folder stays where the player keeps it.
static func owned(folder: String, path: String) -> bool:
    # Directly inside the pack folder: a path that climbs out of it with
    # ".." is not the game's, whatever it begins with.
    var name := path.get_file()
    return folder.is_absolute_path() and path == folder.path_join(name) \
        and (name.begins_with("github-") or name.begins_with("local-"))


# Takes a folder the game made out of use at once, by renaming it, so no
# thread waits for a large pack's files to be deleted. The background
# installer deletes the renamed folders on a worker (sweep in asset_jobs.gd),
# also after a restart.
static func discard(folder: String, path: String) -> void:
    if not path.is_absolute_path() or not DirAccess.dir_exists_absolute(path):
        return
    var doomed := folder.path_join(".remove-" + Crypto.new().generate_random_bytes(12).hex_encode())
    if DirAccess.rename_absolute(path, doomed) != OK:
        Installer.remove_tree(path)


func add(pack: Dictionary) -> bool:
    var on := enabled.duplicate()
    var off := disabled.duplicate()
    var old := find_id(pack.id) if pack.has("id") else ""
    var path: String = pack.folder
    if old and old != path and (path in on or path in off):
        return false
    if old in on:
        on[on.find(old)] = path
    elif old in off:
        off[off.find(old)] = path
    elif path not in on and path not in off:
        on.append(path)
    if not _commit(on, off):
        return false
    packs.erase(old)
    packs[path] = pack
    _index()
    if old != path and owned(root, old):
        discard(root, old)
    return true


# Uninstall: takes the pack out of this game's lists and discards its files if
# the game installed them.
func remove(path: String) -> bool:
    var on := enabled.duplicate()
    var off := disabled.duplicate()
    on.erase(path)
    off.erase(path)
    if not _commit(on, off):
        return false
    packs.erase(path)
    _index()
    if owned(root, path):
        discard(root, path)
    return true


func change(path: String, delta: int) -> bool:
    var on := enabled.duplicate()
    var off := disabled.duplicate()
    var i := on.find(path)
    if delta:
        if i < 0 or i + delta < 0 or i + delta >= on.size():
            return false
        on.remove_at(i)
        on.insert(i + delta, path)
    elif i >= 0:
        on.erase(path)
        off.append(path)
    elif path in off:
        off.erase(path)
        on.append(path)
    else:
        return false
    if not _commit(on, off):
        return false
    _index()
    return true


func in_use(key: String) -> String:
    if key.get_slice("/", 0) in hidden or not providers.has(key):
        return ""
    return providers[key][0]


func visible_count(path: String) -> int:
    var n := 0
    for key in packs[path].groups:
        if in_use(key) == path:
            n += 1
    return n


static func verify(envelope: Dictionary, public_key := PUBLIC_KEY) -> Dictionary:
    if not public_key or not envelope.get("payload") is String or not envelope.get("signature") is String:
        return {}
    var payload := Marshalls.base64_to_raw(envelope.payload)
    var signature := Marshalls.base64_to_raw(envelope.signature)
    var key := CryptoKey.new()
    var hash := HashingContext.new()
    hash.start(HashingContext.HASH_SHA256)
    hash.update(payload)
    if key.load_from_string(public_key, true) != OK or not Crypto.new().verify(
            HashingContext.HASH_SHA256, hash.finish(), signature, key):
        return {}
    var catalog := Pack.parse(payload)
    if catalog.get("schema") != 1 or not catalog.get("packs") is Array:
        return {}
    var ids := {}
    for entry in catalog.packs:
        if not entry is Dictionary or not entry.get("games") is Array or not entry.games \
                or not entry.games[0] is String or not Pack.valid(entry, entry.games[0]) \
                or ids.has(entry.id) or not Pack.matches(entry.get("tag"), "[a-z0-9][a-z0-9.-]{0,79}") \
                or not Pack.matches(entry.get("sha256"), "[0-9a-f]{64}") or not entry.get("bytes") is float \
                or entry.bytes < 100 or entry.bytes > Pack.MAX_ZIP or not entry.get("coverage") is Dictionary \
                or not entry.get("previews") is Array or entry.previews.size() > 4:
            return {}
        ids[entry.id] = true
        for sample in entry.previews:
            if not sample is Dictionary or not sample.get("key") is String \
                    or not sample.get("artist") is String or not sample.get("png") is String:
                return {}
    return catalog


static func download_url(entry: Dictionary, releases := URL) -> String:
    return releases + "download/%s/%s-%s.zip" % [entry.tag, entry.id, entry.version]
