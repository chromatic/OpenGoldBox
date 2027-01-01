extends "quick_save_tests.gd"

func admin_key(code: Key, unicode := 0) -> void:
    for down in [true, false]:
        var event := InputEventKey.new()
        event.keycode = code
        event.unicode = unicode
        event.pressed = down
        root.push_input(event, true)
    await settle()


func open_sequence() -> void:
    await admin_key(KEY_ASCIITILDE, 126)
    await admin_key(KEY_3)
    await admin_key(KEY_X)
    await admin_key(KEY_Q)


func options(list: OptionButton) -> Array:
    return range(list.item_count).map(func(row): return list.get_item_text(row))


func select_option(list: OptionButton, label: String) -> void:
    var row := options(list).find(label)
    require(row >= 0, "Choose " + label)
    list.select(row)
    list.item_selected.emit(row)
    await settle()


func inventory_names(slot: int) -> Array:
    var card := town().get_node("%%PartyList/Rows/Member%d" % slot)
    card.emit_signal("inventory_requested")
    await settle()
    var inventory := town().get_node("InventoryPanel")
    require(inventory.visible, "Open the recipient's inventory")
    var rows: Array = inventory.get_node("%Items").get("_rows")
    var received := rows.map(func(row): return row[0])
    await press("CampaignTown/InventoryPanel/%Close")
    return received


func check_panel_fit(panel: Window) -> void:
    if DisplayServer.get_name() == "headless":
        return
    var body: MarginContainer = panel.get_node("Body")
    var rows: VBoxContainer = body.get_node("Rows")
    var footer: HBoxContainer = rows.get_node("Actions")
    var below_footer := float(panel.size.y) - rows.position.y - footer.get_rect().end.y
    var padding := float(body.get_theme_constant("margin_bottom"))
    require(absf(below_footer - padding) <= 1.0,
        "Admin Panel ends one normal margin below its footer, got %s for a margin of %s" %
        [below_footer, padding])
    require(rows.get_combined_minimum_size().x <= rows.size.x,
        "The Admin Panel gives the character actions enough room")
    var close: Button = footer.get_node("Close")
    var reveal: Button = rows.get_node("Map/RevealMap")
    var hide := rows.get_node_or_null("Map/HideMap") as Button
    require(hide != null and hide.is_visible_in_tree(), "The Admin Panel shows Hide Entire Map")
    if hide == null:
        return
    require(absf(close.get_rect().end.x - footer.size.x) <= 1.0,
        "Close sits at the right edge of the bottom row")
    require(hide.position.x >= reveal.get_rect().end.x and
        is_equal_approx(hide.position.y, reveal.position.y) and hide.get_rect().end.x <= rows.size.x + 1.0,
        "Hide Entire Map fits immediately to the right of Reveal Entire Map")


func admin_shop(panel: Window) -> void:
    const PANEL := "AdminPanel/Body/Rows/"
    await press(PANEL + "Actions/Shop")
    var dialog: Window = panel.get_node("AdminShop")
    require(dialog != null and dialog.visible, "Admin Shop opens a separate list")
    var category: OptionButton = dialog.get_node("Body/Rows/Filters/Category")
    var who: OptionButton = dialog.get_node("Body/Rows/Filters/Character")
    var query: LineEdit = dialog.get_node("Body/Rows/Search/Name")
    var list: ItemList = dialog.get_node("Body/Rows/Items")
    var give: Button = dialog.get_node("Body/Rows/Actions/Give")
    var footer: HBoxContainer = dialog.get_node("Body/Rows/Actions")
    var status: Label = dialog.get_node("Body/Rows/Status")
    var footer_top := footer.get_rect().position.y
    require(category.get_item_text(category.selected) == "All" and list.item_count > 50,
        "Admin Shop opens on the full catalog")
    require(options(category) == ["All Armor", "All Weapons", "Other", "All", "Usable Armor", "Usable Weapons"],
        "The Admin Shop uses the normal category labels")
    await select_option(who, "Corvin Mallory")
    await select_option(category, "All Weapons")
    query.text = "bOw"
    query.text_changed.emit(query.text)
    await settle()
    var all_bows := range(list.item_count).map(func(i): return list.get_item_text(i))
    require(all_bows.any(func(label): return "composite long" in label.to_lower()) and
        all_bows.any(func(label): return "short bow +1" in label.to_lower()),
        "Mixed case substring search finds mundane and magical bows: " + str(all_bows))
    var row := all_bows.find_custom(func(label): return "short bow +1" in label.to_lower())
    list.select(row)
    list.item_selected.emit(row)
    var selected_item = list.get_item_metadata(row)
    await select_option(who, "Hilde Varrow")
    require(list.get_selected_items() == PackedInt32Array([row]) and
        list.get_item_metadata(row) == selected_item and not give.disabled,
        "Changing the recipient keeps the same item selected and ready to give")
    require(dialog.get_node("Body/Rows/Search/Label").text == "Filter",
        "The text field is labeled Filter beside the separate category control")
    require(not status.visible and is_equal_approx(footer.get_rect().position.y - list.get_rect().end.y,
        float(dialog.get_node("Body/Rows").get_theme_constant("separation"))),
        "The list uses the available space down to the footer when there is no status")
    await press("AdminPanel/AdminShop/Body/Rows/Actions/Give")
    require(status.visible and "Hilde Varrow" in status.text, "The grant names the new recipient")
    if DisplayServer.get_name() != "headless":
        require(list.size.y > 0 and is_equal_approx(footer.get_rect().position.y, footer_top),
            "The visible list scrolls above a fixed footer when the grant status appears")
    query.text = "no-such-item-for-this-filter"
    query.text_changed.emit(query.text)
    await settle()
    require(list.item_count == 0 and give.disabled, "No results clears the highlighted item and disables Give")
    query.clear()
    query.text_changed.emit(query.text)
    await settle()
    require(list.item_count > all_bows.size(), "Clearing Name leaves the weapon category active")
    await select_option(category, "Usable Weapons")
    var fighter_count := list.item_count
    list.select(0)
    list.item_selected.emit(0)
    var usable_item = list.get_item_metadata(0)
    await select_option(who, "Corvin Mallory")
    require(list.item_count == fighter_count and list.get_selected_items() == PackedInt32Array([0]) and
        list.get_item_metadata(0) == usable_item and not give.disabled,
        "Changing recipients leaves the current Usable Weapons list and selection alone")
    await select_option(category, "All Weapons")
    await select_option(category, "Usable Weapons")
    require(list.item_count < fighter_count, "Changing category reapplies the usable filter for the current recipient")
    await select_option(category, "Other")
    query.text = "potion"
    query.text_changed.emit(query.text)
    await settle()
    require(list.item_count > 0, "The catalog includes consumables")
    var potion := list.get_item_text(0)
    list.select(0)
    list.item_selected.emit(0)
    await press("AdminPanel/AdminShop/Body/Rows/Actions/Give")
    await press("AdminPanel/AdminShop/Body/Rows/Actions/Close")
    require(not dialog.visible and panel.visible, "Closing Admin Shop returns to Admin Panel")
    check_panel_fit(panel)
    require("5000 GP" in panel.get_node("Body/Rows/PartyGold").text.replace(",", ""), "Giving items did not spend party gold")
    await press(PANEL + "Actions/Close")
    var hilde_names := await inventory_names(1)
    var corvin_names := await inventory_names(3)
    require(hilde_names.any(func(label): return "short bow +1" in label.to_lower()) and
        corvin_names.any(func(label): return potion.to_lower() in label.to_lower()),
        "The magical weapon and the consumable landed in different character inventories")


func character_record(slot: int) -> String:
    var card := town().get_node("%%PartyList/Rows/Member%d" % slot)
    card.emit_signal("opened")
    await settle()
    var record: Window = current_scene.get_node("TownSheet")
    require(record.visible, "Open the character record")
    var sheet: Control = record.get_node("Sheet")
    var details: String = sheet.sheet_text() if sheet.visible else record.get_node("Text").get_parsed_text()
    await press("TownSheet/Close")
    return details


func admin_level_up(panel: Window) -> void:
    const PANEL := "AdminPanel/Body/Rows/"
    var other_before := await character_record(0)
    var before := await character_record(1)
    await open_sequence()
    var status: Label = panel.get_node("Body/Rows/Status")
    var who: OptionButton = panel.get_node("Body/Rows/Spells/Character")
    await select_option(who, "Hilde Varrow")
    var spells: HBoxContainer = panel.get_node("Body/Rows/Spells")
    var level_up: Button = spells.get_node_or_null("LevelUp")
    require(level_up != null, "The Admin Panel offers Level Up for the selected character")
    if level_up == null:
        return
    require(level_up.text == "Level Up" and level_up.get_index() == spells.get_node("EnableSpells").get_index() + 1,
        "Level Up is directly to the right of Enable All Spells")
    await press(PANEL + "Spells/LevelUp")
    require(status.text == "Hilde Varrow is now level 2.", "Level Up reports the recipient and new level")
    await press(PANEL + "Actions/Close")
    var after := await character_record(1)
    var first_level := RegEx.create_from_string(r"(?m)(^Fighter 1\b|\bLevel 1 /)")
    var second_level := RegEx.create_from_string(r"(?m)(^Fighter 2\b|\bLevel 2 /)")
    require(first_level.search(before) != null and second_level.search(after) != null,
        "The character record shows Hilde's actual advancement from level one to level two")
    require(await character_record(0) == other_before, "Level Up affects only the selected character")


func original_haste(slot: int, cast_it: bool) -> void:
    town().get_node("%%PartyList/Rows/Member%d" % slot).pressed.emit()
    await settle()
    await press("CampaignTown/%Cast")
    var cast_panel: Control = town().get_node("CastPanel")
    var spells: OptionButton = cast_panel.get_node("%Action")
    var haste := options(spells).find_custom(func(label): return "Haste" in label)
    require(haste >= 0, "The original-rules character can cast a third-level spell in exploration")
    var hover: StyleBoxFlat = spells.get_popup().get_theme_stylebox("panel", "TooltipPanel") as StyleBoxFlat
    require(hover != null and is_equal_approx(hover.bg_color.a, 0.9),
        "Exploration spell tooltips have a 90 percent opaque background")
    if cast_it:
        await select_option(spells, spells.get_item_text(haste))
        await press("CampaignTown/CastPanel/%Use")
        require(options(spells).all(func(label): return not "Haste" in label),
            "Casting Haste through the normal menu consumed the granted spell")
    if cast_panel.visible:
        await press("CampaignTown/CastPanel/%Close")


func check_admin_in_combat(fight: Control, production: bool) -> void:
    var end_turn: Button = fight.get_node("%End")
    var initiative: Window = fight.get_node("InitiativeChoice")
    var decline: Button = fight.get_node("%Decline")
    for frame in range(900):
        if initiative.visible:
            initiative.get_node("Keep").pressed.emit()
        elif decline.is_visible_in_tree() and not decline.disabled:
            decline.pressed.emit()
        elif end_turn.is_visible_in_tree() and not end_turn.disabled:
            break
        await settle()
    require(end_turn.is_visible_in_tree() and not end_turn.disabled, "Combat reaches a player turn")
    var heading: Label = fight.get_node("%LogHeader")
    var before := heading.text
    var board: Dictionary = fight.battlefield_visuals()
    await open_sequence()
    var panel := current_scene.get_node_or_null("AdminPanel") as Window
    if production:
        require(panel == null, "The production build also excludes the combat shortcut")
        return
    require(panel != null and panel.visible, "The hidden key sequence opens the Admin Panel during combat")
    if panel == null or not panel.visible:
        return
    require(not fight.is_processing() and not fight.is_processing_input(), "Combat pauses while the panel is open")
    for action in ["Gold/AddGold", "Spells/EnableSpells", "Spells/LevelUp", "Actions/Shop", "Map/RevealMap", "Map/HideMap"]:
        require(panel.get_node("Body/Rows/" + action).disabled, action + " is unavailable during combat")
    check_panel_fit(panel)
    await admin_key(KEY_LEFT)
    await admin_key(KEY_ESCAPE)
    require(not panel.visible and fight.is_processing() and fight.is_processing_input(),
        "Escape restores the paused combat screen")
    var after: Dictionary = fight.battlefield_visuals()
    require(heading.text == before and after["overlays"] == board["overlays"],
        "The sequence and panel leave the turn and selection intact")
    await admin_key(KEY_I)
    var gear := fight.get_node_or_null("CombatInventory") as Window
    require(gear != null and gear.visible, "The ordinary Inventory shortcut still works after closing Admin")
    if gear == null:
        return
    await admin_key(KEY_ESCAPE)
    require(not gear.visible, "Return to the same combat turn")


func check_spells(panel: Window) -> void:
    var who: OptionButton = panel.get_node("Body/Rows/Spells/Character")
    const ENABLE := "AdminPanel/Body/Rows/Spells/EnableSpells"
    await select_option(who, "Aveline Harrow")
    await press(ENABLE)
    require("ready to cast" in panel.get_node("Body/Rows/Status").text, "The cleric's spell list is ready")
    await select_option(who, "Corvin Mallory")
    await press(ENABLE)
    require("ready to cast" in panel.get_node("Body/Rows/Status").text, "The wizard's spell list is ready")
    if rules == "original":
        await select_option(who, "Sylvaine Ashgrove")
        await press(ENABLE)
        require("ready to cast" in panel.get_node("Body/Rows/Status").text,
            "The fighter/magic-user gets her casting class's spells")
    await press("AdminPanel/Body/Rows/Actions/Close")
    if rules == "original":
        await original_haste(5, false)
        await original_haste(3, true)
    current_scene.call("start_check_fight")
    await settle()
    var fight: Control = current_scene.get_node("CampaignCombat")
    await check_admin_in_combat(fight, false)
    var fight_log: RichTextLabel = fight.get_node("%Log")
    var initiative: Window = fight.get_node("InitiativeChoice")
    var end_turn: Button = fight.get_node("%End")
    var cast: Button = fight.get_node("%Cast")
    var decline: Button = fight.get_node("%Decline")
    var cast_spell := false
    var finished := rules == "original"
    var seen_cleric := false
    var prompt: Window = fight.get_node("CombatChoices")
    var choices: ItemList = prompt.get_node("%Choices")
    for frame in range(900):
        if initiative.visible:
            initiative.get_node("Keep").pressed.emit()
        elif decline.is_visible_in_tree() and not decline.disabled:
            decline.pressed.emit()
        elif end_turn.is_visible_in_tree() and not end_turn.disabled:
            var turn: String = fight.get_node("StatusStack/Turn").text
            if "Aveline Harrow" in turn and not seen_cleric:
                cast.pressed.emit()
                await settle()
                var has_above := range(choices.item_count).any(func(row):
                    return choices.get_item_text(row).begins_with("Prayer" if rules == "original" else "Spirit Guardians"))
                require(prompt.visible and has_above, "The cleric has her own list in the Cast dialog")
                if rules == "original":
                    var prayer := range(choices.item_count).find_custom(func(row):
                        return choices.get_item_text(row).begins_with("Prayer"))
                    var description := choices.get_item_tooltip(prayer)
                    require("+1" in description and "−1" in description
                        and "attack rolls" in description and "saving throws" in description
                        and "1 minute per caster level" in description and not "0 minutes" in description,
                        "Prayer describes its signed attack and save modifiers and scaling: " + description)
                var hover: StyleBoxFlat = choices.get_theme_stylebox("panel", "TooltipPanel") as StyleBoxFlat
                require(hover != null and is_equal_approx(hover.bg_color.a, 0.9)
                    and is_equal_approx(choices.get_theme_color("font_color", "TooltipLabel").a, 1.0),
                    "Combat spell tooltips have a 90 percent opaque background and fully opaque text")
                require(not range(choices.item_count).any(func(row): return choices.get_item_text(row).begins_with("Fireball")),
                    "Granting the cleric spells does not mix in wizard spells")
                prompt.hide()
                seen_cleric = true
            elif "Corvin Mallory" in turn and not cast_spell and not finished:
                cast.pressed.emit()
                await settle()
                var mirror := range(choices.item_count).find_custom(func(row):
                    return choices.get_item_text(row) == "Mirror Image" and not choices.is_item_disabled(row))
                require(prompt.visible and mirror >= 0, "A first-level wizard can cast Mirror Image")
                choices.select(mirror)
                choices.item_activated.emit(mirror)
                await settle()
                var visuals: Dictionary = fight.battlefield_visuals()
                var overlays: Array = visuals["overlays"]
                var target := overlays.find_custom(func(entry): return entry["kind"] == "target")
                if target >= 0:
                    var cell: Vector2i = overlays[target]["cell"]
                    fight.get_node("CombatLayout").call("center_on", cell, visuals["zoom"])
                    await settle()
                    var canvas: Control = fight.get_node("BattlefieldScroll/Canvas")
                    var where: Vector2 = canvas.get_global_transform_with_canvas() * (
                        (Vector2(cell) + Vector2(0.5, 0.5)) * fight.cell_pixels())
                    for down in [true, false]:
                        var click := InputEventMouseButton.new()
                        click.button_index = MOUSE_BUTTON_LEFT
                        click.pressed = down
                        click.position = where
                        root.push_input(click, true)
                cast_spell = true
            else:
                end_turn.pressed.emit()
        if "casts Mirror Image" in fight_log.get_parsed_text() or "gains Mirror Image" in fight_log.get_parsed_text():
            finished = true
        if finished and seen_cleric:
            break
        await settle()
    require(finished and seen_cleric, "The ordinary combat engine resolved the granted higher-level spell: selected=%s cast=%s cleric=%s " % [cast_spell, finished, seen_cleric] + fight_log.get_parsed_text().right(1200))


func run_checks() -> void:
    root.gui_embed_subwindows = true
    Engine.time_scale = 8
    change_scene_to_file("res://scenes/startup.tscn")
    await reach_exploring()
    await reach_saving()
    var before := location()
    await admin_key(KEY_ASCIITILDE, 126)
    await admin_key(KEY_3)
    await admin_key(KEY_X)
    var panel := current_scene.get_node_or_null("AdminPanel") as Window
    require(panel == null or not panel.visible, "The partial sequence leaves the test panel closed")
    await admin_key(KEY_R)
    await admin_key(KEY_Q)
    panel = current_scene.get_node_or_null("AdminPanel")
    require(panel == null or not panel.visible, "An incorrect sequence leaves the test panel closed")
    await open_sequence()
    panel = current_scene.get_node_or_null("AdminPanel")
    if OS.get_cmdline_user_args().has("--production-check"):
        require(panel == null, "The production build does not respond to the test shortcut")
        current_scene.call("start_check_fight")
        await settle()
        await check_admin_in_combat(current_scene.get_node("CampaignCombat"), true)
        print("Production test shortcut absent")
        quit(0)
        return
    require(panel != null and panel.visible and location() == before,
        "The complete shortcut opens the test panel without moving the party")
    check_panel_fit(panel)
    if DisplayServer.get_name() != "headless":
        var display := root.get_node("DisplayLayout")
        var original_percent: int = display.percent
        require(display.set_text_size(200), "Enlarge the Admin Panel text")
        await settle()
        check_panel_fit(panel)
        require(display.set_text_size(original_percent), "Restore the test's text size")
        await settle()
    await admin_key(KEY_ESCAPE)
    require(not panel.visible, "Escape closes the Admin Panel immediately")
    await open_sequence()
    var status: Label = panel.get_node("Body/Rows/Status")
    var amount: LineEdit = panel.get_node("Body/Rows/Gold/Amount")
    var gold := panel.get_node_or_null("Body/Rows/PartyGold") as Label
    require(gold != null and gold.visible and gold.text.begins_with("Party gold:") and
        gold.get_index() == amount.get_parent().get_index() + 1,
        "The visible Party gold total sits directly below Add Gold")
    var secret_doors: CheckBox = panel.get_node("Body/Rows/Map/ShowAllSecretDoors")
    require(secret_doors.get_theme_stylebox("normal") is StyleBoxEmpty and
        secret_doors.get_theme_icon("unchecked").get_size().x >= 12.0 and
        secret_doors.size_flags_horizontal == Control.SIZE_SHRINK_BEGIN and
        secret_doors.focus_mode == Control.FOCUS_ALL,
        "Secret Doors is a compact plain checkbox with a visible icon and keyboard focus")
    var balance := RegEx.create_from_string(r"([0-9,]+) GP")
    var prior := int(balance.search(gold.text).get_string(1).replace(",", ""))
    amount.text = "-1"
    await press("AdminPanel/Body/Rows/Gold/AddGold")
    require("positive whole number" in status.text and
        int(balance.search(gold.text).get_string(1).replace(",", "")) == prior,
        "A negative amount shows an error and leaves the gold total visible")
    check_panel_fit(panel)
    amount.text = str(5000 - prior)
    await press("AdminPanel/Body/Rows/Gold/AddGold")
    require(balance.search(gold.text) != null and "5000 GP" in gold.text.replace(",", ""),
        "Add Gold credits the shared balance")
    await admin_shop(panel)
    await admin_level_up(panel)
    await open_sequence()
    require("5000 GP" in gold.text.replace(",", ""), "Level Up does not charge the party")
    await check_spells(panel)
    print("Admin panel checks passed")
    quit(0)
