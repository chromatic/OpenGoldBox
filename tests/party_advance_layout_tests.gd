extends SceneTree

func _initialize() -> void:
    call_deferred("run_checks")


func run_checks() -> void:
    root.size = Vector2i(1920, 1080)
    await process_frame
    var list := ItemList.new()
    list.set_script(load("res://scenes/party_roster.gd"))
    list.size = Vector2(500, 120)
    list.fixed_icon_size = Vector2i(100, 100)
    list.add_item("Ari")
    root.add_child(list)
    list.call("show_members", [PackedStringArray(["Ari", "Fighter", "Human", "Female"])])
    var roster_arrow: Button = load("res://scenes/control_templates/party_advance.tscn").instantiate()
    list.add_child(roster_arrow)
    await process_frame
    # The roster's Level up stands at the row's lower right, on its last line,
    # which ends short of it; the name keeps the row's whole width.
    if not roster_arrow.call("place_in_roster", 0) or not list.get_rect().encloses(roster_arrow.get_rect()):
        push_error("Roster Level up must be visible inside its list")
        quit(1)
        return
    var item := list.get_item_rect(0)
    var last_line: float = list.call("last_line_center", 0)
    if roster_arrow.text != "Level up" or roster_arrow.get_rect().end.x > item.end.x or \
            absf(roster_arrow.get_rect().get_center().y - last_line) > 1 or \
            roster_arrow.position.x < float(list.call("text_left", 0)):
        push_error("Roster Level up must stand labelled at the right of the row's last line: %s in %s" %
            [roster_arrow.get_rect(), item])
        quit(1)
        return
    if float(list.call("last_line_end", 0)) > roster_arrow.position.x:
        push_error("The roster's last line must end before its Level up")
        quit(1)
        return
    roster_arrow.hide()
    if float(list.call("last_line_end", 0)) != INF:
        push_error("Without Level up the last line keeps the row's width")
        quit(1)
        return
    # The town's row, with its portrait: Level up stands beside a short name,
    # and under a name too long to share its line, which keeps its width.
    var row := Button.new()
    row.set_script(load("res://scenes/party_member_row.gd"))
    row.size = Vector2(400, 112)
    root.add_child(row)
    var town_arrow: Button = load("res://scenes/control_templates/party_advance.tscn").instantiate()
    row.add_child(town_arrow)
    await process_frame
    var lines := PackedStringArray(["Ari", "Fighter"])
    row.call("show_member", null, lines, PackedStringArray(), &"", PackedStringArray(), true)
    var title := row.get_node("Name") as Label
    if absf(town_arrow.position.y - title.position.y) > 1 or town_arrow.position.x < title.get_rect().end.x or \
            not row.get_rect().encloses(town_arrow.get_rect()):
        push_error("Town Level up must follow a short name on its line inside its row")
        quit(1)
        return
    lines[0] = "Aribeth Longname of the Moonsea Coast"
    row.call("show_member", null, lines, PackedStringArray(), &"", PackedStringArray(), true)
    var name_width := title.get_theme_font("font").get_string_size(lines[0], HORIZONTAL_ALIGNMENT_LEFT, -1,
        title.get_theme_font_size("font_size")).x
    if town_arrow.position.y < title.get_rect().end.y or title.get_rect().intersects(town_arrow.get_rect()) or \
            title.size.x < minf(name_width, row.size.x - title.position.x - 20):
        push_error("Town Level up must go under a long name without narrowing it")
        quit(1)
        return
    # A member who will fight for the monsters is named in the original's
    # yellow, over the leader's gold.
    var gold: Color = row.get_theme_color("gold", "OpenGoldPalette")
    if title.get_theme_color("font_color") != gold:
        push_error("The leader is named in gold")
        quit(1)
        return
    row.call("show_member", null, lines, PackedStringArray(), &"", PackedStringArray(), true, true)
    var hostile: Color = row.get_theme_color("hostile", "OpenGoldPalette")
    if title.get_theme_color("font_color") != hostile or hostile == gold:
        push_error("A member who will turn on the party is named in yellow")
        quit(1)
        return
    print("Party advance layout passed")
    quit(0)
