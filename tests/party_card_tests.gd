extends SceneTree

# The party member's card and the combat sidebar that lists it, without game
# files: one card script on both screens, portraits of one size, the red
# health bar, the two tooltips, the Armor Class corner, and room for six
# characters and two hirelings.
const CARD := preload("res://scenes/party_member_row.gd")
const PARTY := [
    ["Gimli", "Dwarf   Fighter", 0, 13], ["Robert", "Half-Elf   Cleric/Fighter/Magic-User", 7, 7],
    ["Jane the Bold", "Human   Fighter", -8, 12], ["Cestus", "Elf   Magic-User", 3, 6],
    ["Durin", "Dwarf   Fighter/Thief", 5, 7], ["Father Lane", "Human   Cleric", 7, 7],
    ["Hireling 1", "Half-Elf   Cleric/Fighter/Magic-User", 20, 20], ["Hireling 2", "Human   Fighter", 1, 20]]


func _initialize() -> void:
    call_deferred("run_checks")


func require(ok: bool, message: String) -> bool:
    if not ok:
        push_error(message)
        quit(1)
    return ok


func settle() -> void:
    for frame in range(6):
        await process_frame


func party_rows(count: int, portrait: Texture2D) -> Array:
    var rows := []
    rows.resize(8)
    for slot in 8:
        rows[slot] = {}
        if slot < count:
            var member: Array = PARTY[slot]
            rows[slot] = {"name": member[0], "identity": member[1], "hp": member[2], "maximum": member[3],
                "armor_class": "AC %d" % (slot - 2), "gear": "Weapon: Long Sword\nArmor: Studded Leather, Shield",
                "vitals": "HP %d / %d\nPoisoned" % [member[2], member[3]],
                "details": "%s\nArmor: Studded Leather Armor, Shield" % member[0],
                "portrait": portrait, "rank_order": slot}
    return rows


# The fight's own sidebar and zoom buttons, without the fight.
func add_sidebar() -> ScrollContainer:
    var fight: Node = load("res://scenes/combat_demo.tscn").instantiate()
    var screen := Control.new()
    root.add_child(screen)
    screen.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
    for path in ["ZoomButtons", "PartyRowsBounds"]:
        var part := fight.get_node(path)
        for node: Node in [part] + part.find_children("*", "", true, false):
            node.owner = null
        fight.remove_child(part)
        screen.add_child(part)
    fight.free()
    return screen.get_node("PartyRowsBounds")


func shown_cards(sidebar: ScrollContainer) -> Array:
    return sidebar.get_node("Cards").get_children().filter(func(card: Button) -> bool: return card.visible)


func check_one_card() -> bool:
    var town: Control = load("res://scenes/rolf_tour.tscn").instantiate()
    var shared := true
    for slot in 8:
        shared = shared and town.get_node("%PartyList/Rows/Member" + str(slot)).get_script() == CARD
    town.free()
    return require(shared, "Exploration and combat show the same card")


func check_cards(sidebar: ScrollContainer) -> bool:
    var cards := shown_cards(sidebar)
    var first: Button = cards[0]
    var red: Color = first.get_theme_color("combat_hp_fill", "OpenGoldPalette")
    if not require(red.r > 0.7 and red.g < 0.3 and red.b < 0.3, "The health bar is red: " + str(red)):
        return false
    for index in cards.size():
        var card: Button = cards[index]
        var member: Array = PARTY[index]
        var portrait: Rect2 = card.portrait_rect()
        var bar: Rect2 = card.health_rect()
        var fill: Rect2 = card.health_fill_rect()
        var title: Label = card.get_node("Name")
        var armor: Label = card.get_node("ArmorClass")
        var detail: Label = card.get_node("Detail")
        var share := clampf(float(member[2]) / member[3], 0, 1)
        if not require(card.get_script() == CARD, "The sidebar lists the shared card") \
                or not require(portrait == first.portrait_rect() and portrait.size.x == portrait.size.y,
                    "%s: portraits share one square, whatever the text's height: %s" % [member[0], portrait]) \
                or not require(bar.position.x > portrait.end.x and bar.position.y == portrait.position.y
                    and bar.size.y == portrait.size.y and bar.end.x < title.position.x,
                    "%s: the bar stands between portrait and text: %s" % [member[0], bar]) \
                or not require(absf(fill.size.y - bar.size.y * share) < 0.5 and absf(fill.end.y - bar.end.y) < 0.01,
                    "%s: the bar fills from the bottom by the hit points left: %s in %s" % [member[0], fill, bar]) \
                or not require(armor.text == "AC %d" % (index - 2) and armor.position.y == title.position.y
                    and absf(armor.get_rect().end.x - (card.size.x - 6)) < 1 and not armor.get_rect().intersects(title.get_rect()),
                    "%s: the corner shows the Armor Class: %s" % [member[0], armor.text]) \
                or not require(detail.text.begins_with(member[1]) and not detail.text.contains("HP") and not detail.text.contains("AC "),
                    "%s: the text has no hit point or Armor Class line: %s" % [member[0], detail.text]) \
                or not require(Rect2(Vector2.ZERO, card.size).encloses(detail.get_rect())
                    and detail.get_visible_line_count() >= detail.get_line_count(),
                    "%s: the card holds its whole text: %s in %s" % [member[0], detail.get_rect(), card.size]):
            return false
        for spot: Vector2 in [portrait.get_center(), bar.get_center()]:
            var hover := card.get_tooltip(spot)
            if not require(hover == "HP %d / %d\nPoisoned" % [member[2], member[3]],
                    "%s: the portrait and bar tell hit points and conditions: %s" % [member[0], hover]):
                return false
        if not require(card.get_tooltip(detail.position + Vector2(4, 4)).contains("Studded Leather Armor"),
                "%s: the text's tooltip names the equipment in full" % member[0]):
            return false
    return true


func check_input(sidebar: ScrollContainer) -> bool:
    var cards := shown_cards(sidebar)
    var selected := []
    var opened := []
    sidebar.member_selected.connect(func(slot: int) -> void: selected.append(slot))
    sidebar.member_opened.connect(func(slot: int) -> void: opened.append(slot))
    sidebar.select_number(8)
    if not require(selected == [7] and not sidebar.select_number(9), "Number keys count the cards: %s" % [selected]):
        return false
    var click := InputEventMouseButton.new()
    click.button_index = MOUSE_BUTTON_LEFT
    click.pressed = true
    click.double_click = true
    click.position = cards[1].get_global_transform() * (cards[1].portrait_rect() as Rect2).get_center()
    root.push_input(click, true)
    if not require(selected == [7, 1] and opened == [1], "A double click selects and opens: %s %s" % [selected, opened]):
        return false
    cards[2].theme_type_variation = &"SelectedMemberRow"
    cards[2].grab_focus()
    for pressed in [true, false]:
        var enter := InputEventKey.new()
        enter.keycode = KEY_ENTER
        enter.pressed = pressed
        root.push_input(enter)
    return require(selected == [7, 1, 2] and opened == [1], "Enter selects in a fight and opens nothing: %s %s" % [selected, opened])


func run_checks() -> void:
    root.size = Vector2i(1920, 1080)
    await settle()
    var image := Image.create_empty(88, 88, false, Image.FORMAT_RGBA8)
    var portrait := ImageTexture.create_from_image(image)
    var sidebar := add_sidebar()
    if not check_one_card():
        return
    # Six members leave the room two hirelings need; eight fill it.
    for count: int in [6, 8]:
        sidebar.set_rows(party_rows(count, portrait))
        await settle()
        var cards := shown_cards(sidebar)
        if not require(cards.size() == count and not sidebar.get_v_scroll_bar().visible
                and sidebar.get_global_rect().encloses(cards[-1].get_global_rect()),
                "%d members fit the sidebar without scrolling: the last ends at %s in %s" %
                [count, cards[-1].get_global_rect().end.y, sidebar.get_global_rect()]):
            return
        if not require(sidebar.get_node("Cards").get_children().all(func(node: Node) -> bool: return node is Button),
                "The sidebar has no rank headings"):
            return
        if not check_cards(sidebar):
            return
    # A fight's rank order decides the places, and the number keys follow it.
    var turned := party_rows(8, portrait)
    for slot in 8:
        turned[slot]["rank_order"] = 7 - slot
    sidebar.set_rows(turned)
    if not require(shown_cards(sidebar)[0].name == "Member7", "The cards stand in rank order"):
        return
    sidebar.set_rows(party_rows(8, portrait))
    await settle()
    if not check_input(sidebar):
        return
    # At large text in the smallest window the text goes under the portrait,
    # whole, and the list scrolls to the acting member.
    root.size = Vector2i(1120, 800)
    if not require(root.get_node("DisplayLayout").set_text_size(200), "Double the text size"):
        return
    var acting := party_rows(8, portrait)
    acting[7]["acting"] = "Acting"
    sidebar.set_rows(acting)
    await settle()
    for card: Button in shown_cards(sidebar):
        var detail: Label = card.get_node("Detail")
        if not require(detail.position.y >= card.portrait_rect().end.y and detail.position.x + detail.size.x <= card.size.x
                and card.size.y >= detail.get_rect().end.y and not detail.text.contains("Dwarf"),
                "Large text stands under the portrait: %s in %s" % [detail.get_rect(), card.size]):
            return
    var actor: Button = shown_cards(sidebar)[7]
    if not require(sidebar.get_global_rect().encloses(actor.get_global_transform() * (actor.health_rect() as Rect2)),
            "The list scrolls to the acting member"):
        return
    print("Party card checks passed")
    quit(0)
