extends SceneTree

# Draws the letters of the distance-field copy of Godot's font ahead of time.
# The game would otherwise draw each one at its first use after every launch,
# which takes seconds in a window smaller than 1920 x 1080 (display_layout.gd).
# A letter left out here is still drawn when first used.
#
#   godot --headless --script tools/distance_field_font.gd -- <output .res>

# Printable ASCII and Latin-1, then the OE ligatures, curly quotes, and ellipsis
# that the French text uses.
const RANGES := [[0x20, 0x7e], [0xa0, 0xff], [0x152, 0x153], [0x2018, 0x201d], [0x2026, 0x2026]]


func _initialize() -> void:
    var arguments := OS.get_cmdline_user_args()
    if arguments.size() != 1:
        printerr("The distance field font needs an output file")
        quit(1)
        return
    quit(0 if bake(arguments[0]) else 1)


func bake(output: String) -> bool:
    var font := ThemeDB.fallback_font.duplicate() as FontFile
    font.multichannel_signed_distance_field = true
    # The game attaches its own fallbacks when it loads the font.
    font.fallbacks = []
    for bounds: Array in RANGES:
        font.render_range(0, Vector2i(font.msdf_size, 0), bounds[0], bounds[1])
    DirAccess.make_dir_recursive_absolute(output.get_base_dir())
    var error := ResourceSaver.save(font, output, ResourceSaver.FLAG_COMPRESS)
    if error != OK:
        printerr("Cannot write ", output, ": ", error_string(error))
    return error == OK
