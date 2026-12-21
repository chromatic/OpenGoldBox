extends RefCounted

# Downloads one file, adding to what an interrupted run left on disk.
# HTTPRequest always starts its file again, and a pack can be 2 GiB.
const REDIRECTS := 5
const SILENCE_MSEC := 60000
var failed := false
# A lost connection or a busy server: the bytes on disk are worth keeping.
var temporary := false
var received := 0
var total := 0
var _client := HTTPClient.new()
var _file: FileAccess
var _secure := false
var _resource := ""
var _asked := false
var _answered := false
var _redirects := 0
var _heard := 0


func _fail(again: bool) -> bool:
    failed = true
    temporary = again
    _client.close()
    _file = null
    return false


func start(url: String, path: String, bytes: int) -> bool:
    total = bytes
    _file = FileAccess.open(path, FileAccess.READ_WRITE if FileAccess.file_exists(path) else FileAccess.WRITE)
    if not _file:
        return _fail(false)
    if _file.get_length() > total:
        _file.resize(0)
    received = _file.get_length()
    _file.seek_end()
    _secure = url.begins_with("https:")
    _client.read_chunk_size = 1048576
    return received == total or _connect(url)


func _connect(url: String) -> bool:
    var parts := RegEx.create_from_string("^(https?)://([^/:]+)(?::([0-9]+))?(/.*)$").search(url)
    # GitHub passes a download on to its file servers. Never follow one to an
    # unencrypted address.
    if not parts or (_secure and parts.get_string(1) != "https"):
        return _fail(false)
    _client.close()
    _resource = parts.get_string(4)
    _asked = false
    _heard = Time.get_ticks_msec()
    var port := parts.get_string(3).to_int() if parts.get_string(3) else -1
    var tls := TLSOptions.client() if parts.get_string(1) == "https" else null
    return _client.connect_to_host(parts.get_string(2), port, tls) == OK or _fail(true)


func _answer() -> void:
    _answered = true
    var code := _client.get_response_code()
    var headers := {}
    for line in _client.get_response_headers():
        headers[line.get_slice(":", 0).to_lower()] = line.substr(line.find(":") + 1).strip_edges()
    if code in [301, 302, 303, 307, 308]:
        _redirects += 1
        if _redirects > REDIRECTS:
            _fail(false)
        else:
            _connect(headers.get("location", ""))
    elif code == 200:
        # The server sent the whole file, not the rest of it.
        _file.resize(0)
        _file.seek(0)
        received = 0
    elif code != 206 or not headers.get("content-range", "").begins_with("bytes %d-" % received):
        _fail(code >= 500 or code == 429)


# Works for about `msec` and returns true once the download has ended: the
# file is whole unless `failed` is set.
func poll(msec: int) -> bool:
    if failed or received == total:
        return true
    var until := Time.get_ticks_msec() + msec
    _client.poll()
    match _client.get_status():
        HTTPClient.STATUS_RESOLVING, HTTPClient.STATUS_CONNECTING, HTTPClient.STATUS_REQUESTING:
            pass
        HTTPClient.STATUS_CONNECTED:
            if not _asked:
                _asked = true
                _answered = false
                _heard = Time.get_ticks_msec()
                var range := PackedStringArray(["Range: bytes=%d-" % received] if received else [])
                if _client.request(HTTPClient.METHOD_GET, _resource, range) != OK:
                    _fail(true)
            elif _answered or not _client.has_response():
                _fail(true)
            else:
                _answer()
        HTTPClient.STATUS_BODY:
            if not _answered:
                _answer()
            while not failed and _client.get_status() == HTTPClient.STATUS_BODY \
                    and Time.get_ticks_msec() < until:
                var chunk := _client.read_response_body_chunk()
                if chunk.is_empty():
                    break
                _heard = Time.get_ticks_msec()
                received += chunk.size()
                if received > total or not _file.store_buffer(chunk):
                    _fail(false)
        _:
            _fail(true)
    if not failed and Time.get_ticks_msec() - _heard > SILENCE_MSEC:
        _fail(true)
    if failed or received == total:
        _client.close()
        _file = null
        return true
    return false
