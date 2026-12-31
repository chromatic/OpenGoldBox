extends RefCounted

const DOOR_MASK := 0x1e0
const PORTAL_MASK := 0x1e00
const RUBBLE_MASK := 0x1e000

enum Kind { DOOR, PORTAL, RUBBLE }


static func draw_edge(canvas: Control, first: Vector2, second: Vector2, marker: Kind) -> void:
    var width := canvas.get_theme_constant("tour_map_door_width", "OpenGoldMetrics")
    if marker == Kind.PORTAL:
        var inset := canvas.get_theme_constant("tour_map_portal_inset_percent", "OpenGoldMetrics") / 100.0
        var gap := canvas.get_theme_constant("tour_map_portal_gap_start_percent", "OpenGoldMetrics") / 100.0
        canvas.draw_multiline(PackedVector2Array([
            first.lerp(second, inset), first.lerp(second, gap),
            second.lerp(first, inset), second.lerp(first, gap),
        ]), canvas.get_theme_color("map_portal", "OpenGoldPalette"), width)
    else:
        var start := canvas.get_theme_constant("tour_map_door_start_percent", "OpenGoldMetrics") / 100.0
        var end := canvas.get_theme_constant("tour_map_door_end_percent", "OpenGoldMetrics") / 100.0
        var color := "map_rubble" if marker == Kind.RUBBLE else "gold"
        canvas.draw_line(first.lerp(second, start), first.lerp(second, end),
            canvas.get_theme_color(color, "OpenGoldPalette"), width)
