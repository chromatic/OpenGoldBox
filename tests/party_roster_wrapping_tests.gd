extends SceneTree

const ROSTER_SCRIPT := preload("res://scenes/party_roster.gd")
const PARTY_PANEL := preload("res://scenes/party_panel.tscn")


func _initialize() -> void:
    call_deferred("run_checks")


func settle() -> void:
    for frame in range(4):
        await process_frame


func add_members(list: ItemList, people: Array, portrait: Texture2D) -> void:
    list.clear()
    for member: PackedStringArray in people:
        list.add_item(member[0], portrait if list.item_count != 1 else null)
    list.call("show_members", people)
    list.force_update_list_size()


func complete_rows_fit(list: ItemList, people: Array) -> bool:
    var displayed: Array = list.get("_lines")
    var font := list.get_theme_font("font")
    var font_size := list.get_theme_font_size("font_size")
    var row_width: float = list.call("_text_width", list.fixed_icon_size.x)
    for index in people.size():
        var row := list.get_item_rect(index)
        var lines: PackedStringArray = displayed[index]
        var line_height := font.get_height(font_size)
        if row.size.y < line_height * lines.size():
            return false
        var original := " ".join(people[index]).replace(" ", "")
        if " ".join(lines).replace("·", "").replace(" ", "") != original:
            return false
        for line in lines:
            if font.get_string_size(line, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size).x > row_width + 1:
                return false
    return true


func run_checks() -> void:
    root.size = Vector2i(1920, 1080)
    await settle()

    # Use the actual Party Roster layout at the desktop size with fixture data.
    var panel: Control = PARTY_PANEL.instantiate()
    root.add_child(panel)
    var list: ItemList = panel.get_node("Roster")
    list.call("set_advancement", true)
    var in_game_width := list.fixed_icon_size.x
    list.call("set_creation_layout", true)
    if list.get_script() != ROSTER_SCRIPT:
        push_error("The party scene must use the checked roster implementation")
        quit(1)
        return

    var image := Image.create_empty(90, 150, false, Image.FORMAT_RGBA8)
    image.fill(Color.WHITE)
    var portrait := ImageTexture.create_from_image(image)
    var people := [
        PackedStringArray(["Aelar", "Cleric 1 / Fighter 1 / Magic-User 1", "Half-Elf", "Male"]),
        PackedStringArray(["Mira", "Fighter", "Elf", "Female"]),
        PackedStringArray(["Bryn", "Thief", "Halfling", "Male"]),
        PackedStringArray(["Cora", "Cleric", "Human", "Female"]),
        PackedStringArray(["Darin", "Fighter", "Dwarf", "Male"]),
        PackedStringArray(["Fenn", "Magic-User", "Human", "Male"]),
    ]
    add_members(list, people, portrait)
    await settle()
    var first: PackedStringArray = list.get("_lines")[0]
    if first.size() < 4 or not complete_rows_fit(list, people) \
            or list.get_item_rect(5).end.y > list.size.y or list.get_v_scroll_bar().visible:
        push_error("Six complete entries must fit at 1920 × 1080: %s, last row %s in %s, scrollbar %s" % [
            first, list.get_item_rect(5), list.size, list.get_v_scroll_bar().visible])
        quit(1)
        return
    if list.fixed_icon_size.x <= in_game_width or list.get_item_icon(0).get_size() != Vector2(90, 150):
        push_error("The roster should give the unchanged portrait texture more space")
        quit(1)
        return

    # Exercise the shared list's compact behavior and two extra hireling rows
    # inside its own viewport, independent of the form's outer scrollbar.
    list.reparent(root)
    panel.free()
    list.set_anchors_and_offsets_preset(Control.PRESET_TOP_LEFT)
    list.size = Vector2(340, 752)
    list.call("set_creation_layout", false)
    if list.fixed_icon_size.x != in_game_width:
        push_error("The in-game roster retains its original portrait sizing")
        quit(1)
        return
    root.size = Vector2i(1600, 1000)
    await settle()
    people[0] = PackedStringArray(["Aelar", "Clérigo 1 / Guerrero 1 / Mago 1", "Semielfo", "Hombre"])
    add_members(list, people, portrait)
    await settle()
    if not complete_rows_fit(list, people):
        push_error("The Spanish class list must fit at the middle window size")
        quit(1)
        return

    root.size = Vector2i(1120, 800)
    var display := root.get_node("DisplayLayout")
    if not display.set_text_size(200):
        push_error("The test could not enable large text")
        quit(1)
        return
    people[0] = PackedStringArray(["Aelar", "Clerc 1 / Guerrier 1 / Magicien 1", "Demi-elfe", "Homme"])
    people.append(PackedStringArray(["Hireling 1", "Fighter", "Human", "Male"]))
    people.append(PackedStringArray(["Hireling 2", "Fighter", "Human", "Female"]))
    add_members(list, people, portrait)
    list.select(0)
    list.grab_focus()
    await settle()
    if not complete_rows_fit(list, people) or not list.get_v_scroll_bar().visible:
        push_error("Large text must wrap complete entries and scroll through every member")
        quit(1)
        return
    for _index in range(7):
        for pressed in [true, false]:
            var event := InputEventKey.new()
            event.keycode = KEY_DOWN
            event.pressed = pressed
            root.push_input(event, true)
    await settle()
    var last_row := list.get_item_rect(7)
    var scroll := list.get_v_scroll_bar().value
    if not list.is_selected(7) or scroll <= 0 or last_row.end.y - scroll > list.size.y + 1:
        push_error("Down must select and reveal the final hireling")
        quit(1)
        return

    # Scroll back to a previous row, then select it with a mouse click.
    var previous := list.get_item_rect(6)
    var bar := list.get_v_scroll_bar()
    bar.value = previous.get_center().y - list.size.y / 2
    previous.position.y -= bar.value
    var clickable := previous.intersection(Rect2(Vector2.ZERO, list.size))
    if not clickable.has_area():
        push_error("Manual scrolling must reveal the preceding member")
        quit(1)
        return
    for pressed in [true, false]:
        var event := InputEventMouseButton.new()
        event.button_index = MOUSE_BUTTON_LEFT
        event.position = list.get_global_transform() * clickable.get_center()
        event.pressed = pressed
        root.push_input(event, true)
    await settle()
    if not list.is_selected(6):
        push_error("Clicking a scrolled row must select that member")
        quit(1)
        return
    print("Party roster wrapping passed")
    quit(0)
