extends RefCounted

# Drives the same picture buttons in the wizard, roster and campaign sheets.
static func check(sheet: Control) -> String:
    var portrait := sheet.find_child("Portrait", true, false) as Control
    if not portrait or not portrait.get_tooltip(Vector2.ZERO).begins_with("HP "):
        return "The portrait offers the displayed member's HP tooltip"
    var icon := sheet.find_child("CombatIcon", true, false) as TextureButton
    if not icon or not icon.texture_normal:
        return "The combat icon is an interactive picture"
    var ready := icon.texture_normal.get_image().get_data()
    var action: Texture2D = sheet._data.get("combat_icon_action_frame")
    if not action or action.get_image().get_data() == ready:
        return "The test character needs distinct Ready and Action frames"
    await _click(icon)
    if icon.texture_normal != action:
        return "Clicking the combat sprite changes Ready to Action"
    await _click(icon)
    if icon.texture_normal.get_image().get_data() != ready:
        return "A second click restores the same Ready pose"
    return ""


static func _click(icon: TextureButton) -> void:
    var window := icon.get_window()
    var root := icon.get_tree().root
    var point := icon.get_global_rect().get_center()
    if window != root:
        point += Vector2(window.position)
    point = root.get_final_transform() * point
    for down in [true, false]:
        var event := InputEventMouseButton.new()
        event.position = point
        event.global_position = point
        event.button_index = MOUSE_BUTTON_LEFT
        event.pressed = down
        root.push_input(event)
    await root.get_tree().process_frame
