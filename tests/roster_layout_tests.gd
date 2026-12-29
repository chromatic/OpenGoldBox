extends SceneTree

# The party roster at the smallest and the design window: the sheet keeps room to
# read beside the portrait, the visible controls fit, and the old standalone
# combat previews are absent. Uses the real character pool.
func _initialize() -> void:
    call_deferred("run_checks")

func require(ok: bool, message: String) -> void:
    if not ok:
        push_error(message)
        quit(1)
        assert(ok, message)

func settle() -> void:
    for frame in range(4):
        await process_frame

func rect(creation: Control, name: String) -> Rect2:
    return (creation.get_node("PartyPanel/" + name) as Control).get_global_rect()

func check_layout(creation: Control, size: Vector2i) -> void:
    root.size = size
    await settle()
    var sheet := rect(creation, "Sheet")
    require(sheet.size.x >= 400, "The sheet is %d px wide at %s" % [sheet.size.x, size])
    var portrait := rect(creation, "Portrait")
    var window := root.get_visible_rect()
    for name in ["Sheet", "InventoryAction", "ActionRow1/Create", "Pool", "Load"]:
        require(preload("ui_audit_checks.gd").reachable_bounds(creation.get_node("PartyPanel/" + name), window).encloses(rect(creation, name)), "%s fits the window at %s" % [name, size])
        if name != "Pool" and name != "Load":
            require(not portrait.intersects(rect(creation, name)),
                "The portrait clears %s at %s" % [name, size])
    require(not rect(creation, "InventoryAction").intersects(rect(creation, "ActionRow1/Create")),
        "The inventory button clears the party controls at %s" % size)

func check_file_actions(creation: Control) -> void:
    var display := root.get_node("DisplayLayout")
    for size in [Vector2i(1120, 800), Vector2i(1600, 1000), Vector2i(1920, 1080)]:
        root.size = size
        for scale in [100, 200]:
            display.set_text_size(scale)
            await settle()
            var expected := creation.get_node("PartyPanel/Save").get_theme_font_size("font_size") as int
            for child: Button in creation.get_node("PartyPanel").find_children("*", "Button"):
                if not child.is_visible_in_tree():
                    continue
                require(child.get_theme_font_size("font_size") == expected,
                    "%s uses the roster action font at %s and %d%%" % [child.name, size, scale])
            var preceding := Rect2()
            for path in ["Save", "Load", "Pool"]:
                var button := creation.get_node("PartyPanel/" + path) as Button
                var style := button.get_theme_stylebox("normal")
                var font := button.get_theme_font("font")
                var line := font.get_height(button.get_theme_font_size("font_size"))
                var bounds := button.get_global_rect()
                require(bounds.size.y >= maxf(44.0, line + style.get_minimum_size().y),
                    "%s leaves room for the full label at %s and %d%%" % [path, size, scale])
                require(root.get_visible_rect().encloses(bounds) and not preceding.intersects(bounds),
                    "%s stays inside the header at %s and %d%%" % [path, size, scale])
                preceding = bounds
    display.set_text_size(100)
    await settle()

func check_toolbar(creation: Control) -> void:
    root.size = Vector2i(1920, 1080)
    await settle()
    var roster := creation.get_node("PartyPanel/Roster") as ItemList
    var menu := creation.get_node("PartyPanel/MemberMenu") as MenuButton
    var popup := menu.get_popup()
    var sheet := creation.get_node("PartyPanel/CharacterSheet") as Control
    if sheet.visible:
        var name := roster.get_item_text(roster.get_selected_items()[0]).get_slice("\n", 0).trim_prefix("★ ")
        var character_record: String = sheet.sheet_text()
        require(not character_record.contains(name) and character_record.contains("Age ")
                and character_record.contains("Advancement"),
            "The Original Rules roster supplies the name while the sheet retains its other sections")
    var portrait := rect(creation, "Portrait")
    var previous := Rect2()
    for path in ["InventoryAction", "ActionRow2/Modifiers", "ActionRow2/SavingThrows",
        "MemberMenu", "Save", "Load", "Pool"]:
        var bounds := rect(creation, path)
        require(bounds.end.y <= roster.position.y and bounds.position.x >= previous.end.x
                and not portrait.intersects(bounds),
            "%s is in the desktop toolbar above the roster" % path)
        previous = bounds

    var create := rect(creation, "ActionRow1/Create")
    var back := rect(creation, "ActionRow2/Close")
    var explore := rect(creation, "ActionRow2/Explore")
    require(create.position.y >= roster.get_rect().end.y and create.size.x < roster.size.x,
        "Create character is compact and remains below the roster")
    require(back.end.x < explore.position.x and explore.end.x <= root.get_visible_rect().end.x,
        "Return and begin adventuring stay together in the compact footer")

    menu.grab_focus()
    for down in [true, false]:
        var key := InputEventKey.new()
        key.keycode = KEY_ENTER
        key.pressed = down
        root.push_input(key, true)
    await settle()
    require(popup.visible, "Enter opens the focused Member menu")
    require(popup.item_count == 2 and popup.get_item_text(0) == "Make leader"
        and popup.get_item_text(1) == "Export character",
        "An active member offers its leadership and export actions")
    popup.hide()
    await settle()
    var active_before := roster.get_item_text(roster.get_selected_items()[0])
    roster.grab_focus()
    for down in [true, false]:
        var key := InputEventKey.new()
        key.keycode = KEY_R
        key.pressed = down
        root.push_input(key, true)
    await settle()
    require(roster.get_item_text(roster.get_selected_items()[0]) == active_before
        and not active_before.contains("(Reserve)") and not creation.has_node("PartyPanel/ActionRow1/Remove"),
        "The former shortcut leaves the selected member active")
    TranslationServer.set_locale("fr")
    menu.show_popup()
    require(popup.get_item_text(1) == "Exporter le personnage", "Export follows the active language")
    popup.hide()
    TranslationServer.set_locale("en")

func run_checks() -> void:
    TranslationServer.set_locale("en")
    change_scene_to_file("res://scenes/character_creation.tscn")
    await settle()
    var creation := current_scene as Control
    creation.get_node("Party").pressed.emit()
    await settle()
    require(not (creation.get_node("PartyPanel/Status") as Label).text.contains("PC"),
        "The status line speaks of characters")
    creation.get_node("PartyPanel/Pool").pressed.emit()
    var choices: ItemList = creation.get_node("PoolModal/List")
    require(choices.item_count > 0, "The pool supplies a character")
    choices.select(0)
    choices.item_selected.emit(0)
    creation.get_node("PoolModal/Add").pressed.emit()
    creation.get_node("PoolModal/Close").pressed.emit()
    await settle()
    for obsolete in ["ReadySprite", "ActionSprite", "ReadyLabel", "ActionLabel"]:
        require(not creation.has_node("PartyPanel/" + obsolete),
            "The roster omits the standalone preview control " + obsolete)
    require(creation.has_node("ReadyLabel") and creation.has_node("ActionLabel"),
        "The creation wizard retains its combat preview captions")
    for size in [Vector2i(1120, 800), Vector2i(1920, 1080)]:
        await check_layout(creation, size)
    await check_file_actions(creation)
    await check_toolbar(creation)
    print("Roster layout checks passed")
    quit()
