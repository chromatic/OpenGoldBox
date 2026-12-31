extends RefCounted

const DOOR_MASK := 0x1e0
const PORTAL_MASK := 0x1e00


static func draw_edge(canvas: Control, first: Vector2, second: Vector2, portal: bool) -> void:
    var width := canvas.get_theme_constant("tour_map_door_width", "OpenGoldMetrics")
    if portal:
        var inset := canvas.get_theme_constant("tour_map_portal_inset_percent", "OpenGoldMetrics") / 100.0
        var gap := canvas.get_theme_constant("tour_map_portal_gap_start_percent", "OpenGoldMetrics") / 100.0
        canvas.draw_multiline(PackedVector2Array([
            first.lerp(second, inset), first.lerp(second, gap),
            second.lerp(first, inset), second.lerp(first, gap),
        ]), canvas.get_theme_color("map_portal", "OpenGoldPalette"), width)
    else:
        var start := canvas.get_theme_constant("tour_map_door_start_percent", "OpenGoldMetrics") / 100.0
        var end := canvas.get_theme_constant("tour_map_door_end_percent", "OpenGoldMetrics") / 100.0
        canvas.draw_line(first.lerp(second, start), first.lerp(second, end),
            canvas.get_theme_color("gold", "OpenGoldPalette"), width)
