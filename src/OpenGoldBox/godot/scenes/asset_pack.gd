extends RefCounted

# The group key is also the creator credit key. A replacement consists of one
# portrait/projectile, every wall view, a pose pair or all close-up frames.
const MANIFEST := "asset-pack.json"
const DOWNLOAD_RECEIPT := ".download.json"
const PORTRAITS := "portraits/portraits.json"
const MAX_FILE := 16 * 1024 * 1024
const MAX_ZIP := 2147483647
const FIRST_PARTY_ART := [
    "opengoldbox-fantasy-character-portraits",
    "opengoldbox-pool-art",
    "opengoldbox-pool-art-misc",
    "opengoldbox-pool-art-monsters",
    "opengoldbox-pool-art-npc-portraits",
    "opengoldbox-pool-art-portraits",
    "opengoldbox-pool-art-walls",
]
const WALLS := {
    "far_front": Vector2i(32, 64), "far_extension": Vector2i(32, 64),
    "far_left": Vector2i(32, 128), "far_right": Vector2i(32, 128),
    "middle_front": Vector2i(96, 128), "middle_left": Vector2i(64, 256),
    "middle_right": Vector2i(64, 256), "near_front": Vector2i(224, 256),
    "near_left": Vector2i(64, 352), "near_right": Vector2i(64, 352),
}


static func matches(value: Variant, pattern: String) -> bool:
    return value is String and RegEx.create_from_string("^" + pattern + "$").search(value) != null


static func parse(data: PackedByteArray) -> Dictionary:
    var json := JSON.new()
    if json.parse(data.get_string_from_utf8()) == OK and json.data is Dictionary:
        return json.data
    return {}


static func read_dict(path: String, limit := 2097152) -> Dictionary:
    var file := FileAccess.open(path, FileAccess.READ)
    if not file or file.get_length() > limit:
        return {}
    return parse(file.get_buffer(file.get_length()))


static func save(path: String, data: PackedByteArray) -> bool:
    var tmp := path + ".tmp"
    var file := FileAccess.open(tmp, FileAccess.WRITE)
    if not file:
        return false
    var ok := file.store_buffer(data)
    file.flush()
    ok = ok and file.get_error() == OK
    file.close()
    if ok and DirAccess.rename_absolute(tmp, path) == OK:
        return true
    DirAccess.remove_absolute(tmp)
    return false


static func valid(info: Dictionary, game: String) -> bool:
    if info.get("format") != "opengold-asset-pack-v1" or info.get("content") != "art" \
            or info.get("engine_api") != 1 or not info.get("games") is Array or game not in info.games:
        return false
    for key in ["name", "description", "license", "source", "author"]:
        if not info.get(key) is String or info[key].strip_edges().is_empty() or info[key].length() > 512:
            return false
    return matches(info.get("id"), "[a-z0-9][a-z0-9-]{0,62}") \
        and matches(info.get("version"), "[0-9]{1,6}(\\.[0-9]{1,6}){2}")


static func group(path: String) -> String:
    if path.length() > 180 or path.contains("..") or not matches(path, "[a-zA-Z0-9_./-]+"):
        return ""
    if path == "missiles/boulder.png" or matches(path, "portraits/[a-z0-9_-][a-z0-9_.-]{0,155}\\.png") \
            or matches(path, "portraits/(NPCs|shops)/[A-Za-z0-9_-]+\\.png"):
        return path
    if matches(path, "walls/WALLDEF[0-9]+_DAX_[0-9]+_[0-9]+/[a-z_]+\\.png") \
            and WALLS.has(path.get_file().get_basename()):
        return path.get_base_dir()
    if matches(path, "monsters/mon[0-9]+cha_dax_[0-9]+/[a-z0-9_]+/(ready|action)\\.png") \
            or matches(path, "closeups/pic[0-9]+_dax_[0-9]+/frame_[0-9]+\\.png"):
        return path.get_base_dir()
    return ""


static func groups(files: Dictionary, strict := true) -> Dictionary:
    if files.is_empty() or files.size() > 10000:
        return {}
    var result := {}
    var seen := {}
    var players := false
    for path in files:
        if path == PORTRAITS:
            continue
        var key := group(path)
        if key.is_empty() or seen.has(path.to_lower()):
            if strict:
                return {}
            continue
        seen[path.to_lower()] = true
        players = players or (path.begins_with("portraits/") and path.count("/") == 1)
        if not result.has(key):
            result[key] = []
        result[key].append(path)
    for key: String in result.keys():
        var count: int = result[key].size()
        var complete := true
        match key.get_slice("/", 0):
            "walls":
                complete = count == 10
            "monsters":
                complete = count == 2
            "closeups":
                for i in count:
                    if not files.has(key + "/frame_%d.png" % i):
                        complete = false
                        break
        if not complete:
            if strict:
                return {}
            result.erase(key)
    if strict and players != files.has(PORTRAITS):
        return {}
    return result


static func valid_catalog(data: PackedByteArray, inventory: Dictionary) -> bool:
    var catalog := parse(data)
    var count := 0
    for key: String in inventory:
        if key.begins_with("portraits/") and key.count("/") == 1:
            var entry: Variant = catalog.get(key.get_file())
            if not entry is Dictionary:
                return false
            for field in ["Race", "Gender", "Class"]:
                if not entry.get(field) is String or entry[field].strip_edges().is_empty():
                    return false
            count += 1
    return count > 0 and count == catalog.size()


static func image(data: PackedByteArray, path := "") -> Image:
    if data.size() < 33 or data.size() > MAX_FILE or data.slice(0, 16).hex_encode() != "89504e470d0a1a0a0000000d49484452":
        return null
    var size := Vector2i(data.slice(16, 20).hex_encode().hex_to_int(), data.slice(20, 24).hex_encode().hex_to_int())
    if size.x <= 0 or size.y <= 0 or size.x > 2048 or size.y > 2048:
        return null
    match path.get_slice("/", 0):
        "walls":
            if size != WALLS.get(path.get_file().get_basename()):
                return null
        "monsters":
            if size != Vector2i(128, 128):
                return null
        "closeups":
            if size != Vector2i(352, 422):
                return null
    var png := Image.new()
    if png.load_png_from_buffer(data) != OK or png.get_size() != size:
        return null
    return png


static func scan(folder: String, files: Dictionary, rel := "") -> void:
    var dir := DirAccess.open(folder)
    if not dir:
        return
    for name in dir.get_files():
        if not dir.is_link(name) and (name.ends_with(".png") or rel.path_join(name) == PORTRAITS):
            files[rel.path_join(name)] = ""
    if rel.count("/") < 2:
        for name in dir.get_directories():
            if not dir.is_link(name) and (not rel.is_empty() or name in ["portraits", "monsters", "closeups", "walls", "missiles"]):
                scan(folder.path_join(name), files, rel.path_join(name))


static func local(folder: String, game: String) -> Dictionary:
    var info := read_dict(folder.path_join(MANIFEST))
    if info.get("format") != "opengold-asset-pack-v1" or not info.get("name") is String:
        return {}
    if not info.get("games", [game]) is Array or game not in info.get("games", [game]):
        return {}
    if info.has("id") and not matches(info.id, "[a-z0-9][a-z0-9-]{0,62}"):
        return {}
    var files := {}
    if info.has("files"):
        if not valid(info, game) or not info.files is Dictionary:
            return {}
        for path: String in info.files:
            if (path == PORTRAITS or group(path)) and FileAccess.file_exists(folder.path_join(path)):
                files[path] = ""
        info.erase("files")
    else:
        scan(folder, files)
    info.groups = groups(files, false)
    info.folder = folder
    if not info.get("credits") is Dictionary:
        info.credits = {}
    return info


static func download_size(info: Dictionary) -> int:
    var receipt := read_dict(str(info.folder).path_join(DOWNLOAD_RECEIPT), 1024)
    if receipt.get("id") != info.get("id") or receipt.get("version") != info.get("version"):
        return 0
    var bytes = receipt.get("bytes")
    if (bytes is float or bytes is int) and bytes >= 100 and bytes <= MAX_ZIP:
        return int(bytes)
    return 0


static func installed_size(info: Dictionary) -> int:
    var folder: String = info.folder
    var files := [MANIFEST, PORTRAITS]
    for paths in info.groups.values():
        files.append_array(paths)
    var bytes := 0
    for path: String in files:
        var file := FileAccess.open(folder.path_join(path), FileAccess.READ)
        if file:
            bytes += file.get_length()
    return bytes


static func sample(key: String) -> String:
    match key.get_slice("/", 0):
        "monsters":
            return key + "/ready.png"
        "walls":
            return key + "/near_front.png"
        "closeups":
            return key + "/frame_0.png"
    return key


static func display_credit(info: Dictionary, credit: String) -> String:
    if info.get("id") in FIRST_PARTY_ART and credit in ["OpenGoldBox contributors", "Uncredited"]:
        return ""
    return credit


static func display_license(info: Dictionary) -> String:
    var terms := str(info.get("license", ""))
    if info.get("id") in FIRST_PARTY_ART and terms in ["MPL-2.0", "See source"]:
        return ""
    return terms


static func artist(info: Dictionary, key: String) -> String:
    var credit := str(info.get("credits", {}).get(key, info.get("author", "")))
    return display_credit(info, credit)
