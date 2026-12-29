extends "save_fixture.gd"

const EXPLORATION_INPUT = preload("exploration_test_input.gd")

# Original-data integration: OPENGOLD_GAME_DIR must point at the installed game the
# fixture was written for. The fixture is the party south of the Slums trolls'
# room (trolls.ogs from OPENGOLD_SLUMS_FIXTURES in opengold_expedition_tests).
# The exploration title names the area, the monster close-up says how to start
# the fight and a key starts it, and the finished fight shows no key hints.
const SLOT = "Slums encounter fixture"
# The trolls' close-up, PIC2 record 31, holds five frames. The check gives it
# new art in a new art folder of its own for the length of the run.
const NEW_ART = "user://slums-new-art"
const TROLL_ART = "user://slums-new-art/closeups/pic2_dax_31"
const TROLL_FRAMES = 5
var fixture := ""

func _initialize() -> void:
    for arg in OS.get_cmdline_user_args():
        if arg.begins_with("--slums-fixture="): fixture = arg.trim_prefix("--slums-fixture=")
    call_deferred("run_checks")

func slot_path(slot: String) -> String:
    return ProjectSettings.globalize_path("user://saves/" + slot.to_utf8_buffer().hex_encode() + ".ogs")

func require(ok: bool, message: String) -> void:
    if not ok:
        restore_files(); remove_troll_art(); push_error(message); quit(1); assert(ok, message)

func write_troll_art() -> void:
    DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(TROLL_ART))
    var manifest := FileAccess.open(ProjectSettings.globalize_path(NEW_ART.path_join("asset-pack.json")), FileAccess.WRITE)
    manifest.store_string(JSON.stringify({"format": "opengold-asset-pack-v1", "name": "Slums check", "version": "0"}))
    manifest.close()
    OS.set_environment("OPENGOLD_NEW_ART_DIR", ProjectSettings.globalize_path(NEW_ART))
    for n in range(TROLL_FRAMES):
        var image := Image.create(352, 422, false, Image.FORMAT_RGBA8)
        image.fill(Color(0.1, 0.6, 0.2))
        image.save_png(ProjectSettings.globalize_path(TROLL_ART.path_join("frame_%d.png" % n)))

func remove_troll_art() -> void:
    var folder := ProjectSettings.globalize_path(TROLL_ART)
    if not DirAccess.dir_exists_absolute(folder):
        return
    for name in DirAccess.get_files_at(folder): DirAccess.remove_absolute(folder.path_join(name))
    DirAccess.remove_absolute(folder)

# New close-up art plays in place of the original's, at its size, and the
# 3D view art setting brings back the original's at once, and the new again.
func check_close_up_art() -> void:
    var art: OptionButton = current_scene.get_node("GameMenu/Options/Interface/Page/Choices/WallArt")
    require(town().tour_visuals()["picture"].get_width() == 352, "The trolls' close-up plays its new art")
    art.select(1); art.item_selected.emit(1); await settle(1)
    require(town().tour_visuals()["picture"].get_width() == 88, "Original 3D view art brings back the original close-up at once")
    art.select(0); art.item_selected.emit(0); await settle(1)
    require(town().tour_visuals()["picture"].get_width() == 352, "New 3D view art brings the new close-up back at once")

# The close-up stays, asking for a key, long past the second or two it once
# took to open the fight by itself. Neither the held key that chose to fight
# nor a click ends it; one new key does, and does nothing in the fight.
func check_close_up_waits() -> void:
    var prompt: Control = town().get_node("TourVisuals/FightPrompt")
    var words: Label = prompt.get_node("Text")
    var held := InputEventKey.new()
    held.keycode = KEY_ENTER
    held.pressed = true
    held.echo = true
    root.push_input(held, true)
    var click := InputEventMouseButton.new()
    click.button_index = MOUSE_BUTTON_LEFT
    click.pressed = true
    click.position = prompt.get_global_rect().get_center()
    root.push_input(click, true)
    var seconds := 0.0
    while seconds < 10.0:
        await process_frame
        seconds += root.get_process_delta_time()
        if in_combat() or not prompt.is_visible_in_tree():
            break
    require(not in_combat() and town().tour_visuals().has("picture"), "The close-up waits for a key after %.1f s" % seconds)
    require(prompt.is_visible_in_tree() and words.text == "Press any key to continue", "It says to press a key")
    var scene: Rect2 = town().get_node("%SceneBounds").get_global_rect()
    var passage: Rect2 = town().get_node("%DialogueBounds").get_global_rect()
    require(scene.grow(1).encloses(prompt.get_global_rect()) and not passage.intersects(prompt.get_global_rect()),
        "The words stand on the close-up, not in the dialogue: %s in %s" % [prompt.get_global_rect(), scene])
    require(words.get_visible_line_count() == words.get_line_count(), "The words are whole")
    # Escape opens the menu in the fight and while exploring, so a key let
    # through would show.
    EXPLORATION_INPUT.tap(root, KEY_ESCAPE)
    await settle(2)
    require(in_combat(), "One key opens the fight")
    require(not prompt.is_visible_in_tree(), "The words leave with the close-up")
    require(not current_scene.get_node("GameMenu").visible, "The key does nothing but open the fight")


func settle(frames := 5) -> void:
    for frame in range(frames): await process_frame

func press(path: String) -> void:
    var b: Button = current_scene.get_node(path)
    require(not b.disabled, "Disabled control: " + path)
    b.pressed.emit(); await settle()

func town() -> Control:
    return current_scene.get_node("CampaignTown")

func dialogue() -> String:
    return str(town().get_node("%Dialogue").call("current_passage"))

func in_combat() -> bool:
    return current_scene.has_node("CampaignCombat") and current_scene.get_node("CampaignCombat").is_visible_in_tree()

# The first member leads until another is made leader from its sheet; the
# exploration party list and the party roster both mark the leader with a star.
func check_leader() -> void:
    var first: Button = town().get_node("%PartyList/Rows/Member0")
    var second: Button = town().get_node("%PartyList/Rows/Member1")
    var roster: ItemList = current_scene.get_node("PartyPanel/Roster")
    require(first.get_node("Name").text.begins_with("★ ") and not second.get_node("Name").text.begins_with("★"), "The first member leads: " + first.get_node("Name").text)
    # A card shows race and class, Armor Class, the weapon in hand and the
    # armor worn, and its tooltip tells the hit points and conditions.
    var detail: Label = second.get_node("Detail")
    var weapon: Label = second.get_node("Weapon")
    var armor: Label = second.get_node("Armor")
    require(detail.get_visible_line_count() == 1 and second.get_node("ArmorClass").text.begins_with("AC ")
        and not weapon.text.is_empty() and not armor.text.is_empty()
        and armor.position.y >= weapon.get_rect().end.y - 0.5,
        "A party row lists identity, AC, weapon and armor: " + detail.text)
    require(second.get_tooltip(detail.get_rect().get_center()) == second.get_tooltip(second.portrait_rect().get_center()),
        "A card's details and portrait share one tooltip")
    # The SRD rules also count a feature's uses, which are no condition.
    var hover_lines: PackedStringArray = second.get_tooltip(Vector2.ONE).split("\n")
    require(hover_lines.size() == 3 and hover_lines[0].begins_with("HP ")
        and hover_lines[1] == "Left-click to open Character Record"
        and hover_lines[2] == "Right-click to open Inventory"
        and second.get_node("Status").text.is_empty(),
        "A healthy member's tooltip has its HP and click hints, with a blank status line")
    var sheet: Window = current_scene.get_node("TownSheet")
    for pressed in [true, false]:
        var click := InputEventMouseButton.new()
        click.button_index = MOUSE_BUTTON_LEFT
        click.pressed = pressed
        click.position = detail.get_global_rect().get_center()
        root.push_input(click, true)
    await settle()
    require(second.theme_type_variation == &"SelectedMemberRow"
        and first.theme_type_variation != &"SelectedMemberRow", "A text click selects its member")
    var make: Button = sheet.get_node("MakeLeader")
    require(sheet.visible and not make.disabled, "A member's sheet offers Make leader")
    # The portrait opens the sheet at the top right, beside the name, and
    # scrolls with the text: the sheet's first line is the portrait's height,
    # and the name's column comes before the portrait's (an image is a space
    # in the parsed text).
    var text: RichTextLabel = sheet.get_node("Text")
    var portrait_size := text.get_theme_constant("sheet_portrait_size", "OpenGoldMetrics")
    require(portrait_size == 300 and text.get_line_offset(1) >= portrait_size
        and text.get_parsed_text().begins_with(second.get_node("Name").text),
        "The sheet starts with the member's name beside the 300 px portrait on its right: " + text.get_parsed_text().left(40))
    make.pressed.emit(); await settle()
    require(make.disabled and second.get_node("Name").text.begins_with("★ ") and not first.get_node("Name").text.begins_with("★"), "Make leader moves the star: " + second.get_node("Name").text)
    require(roster.get_item_text(1).begins_with("★ ") and not roster.get_item_text(0).begins_with("★"), "The party roster marks the new leader")
    sheet.get_node("Inventory").pressed.emit(); await settle()
    var inventory: Control = town().get_node("InventoryPanel")
    var second_name := second.accessibility_name.trim_prefix("★ ")
    require(not sheet.visible and inventory.visible and inventory.get_node("%Header").text.begins_with(second_name + " / "),
        "Inventory from the record opens for that member")
    inventory.get_node("%Close").pressed.emit(); await settle()
    require(sheet.visible and text.get_parsed_text().begins_with(second_name),
        "Closing Inventory returns to the same character record")
    sheet.get_node("Close").pressed.emit(); await settle()
    var right_click := InputEventMouseButton.new()
    right_click.button_index = MOUSE_BUTTON_RIGHT
    right_click.pressed = true
    first.call("_gui_input", right_click)
    await settle()
    require(not sheet.visible and inventory.visible and inventory.get_node("%Header").text.begins_with(first.accessibility_name + " / "),
        "Right-click opens the clicked member's inventory directly")
    inventory.get_node("%Close").pressed.emit(); await settle()
    require(not sheet.visible and not inventory.visible, "The shortcut returns directly to exploration")
    second.pressed.emit(); await settle()

# Auto-equip (EQUIP-1): the gameplay setting controls both unidentified
# magic equipment and the member's strategy in Inventory.
func check_auto_equip() -> void:
    var gameplay: Control = current_scene.get_node("GameMenu/Options/Gameplay/Scroll/Page")
    var auto_equip: OptionButton = gameplay.get_node("Choices/AutoEquip")
    var member: Button = town().get_node("%PartyList/Rows/Member0")
    var inventory: Control = town().get_node("InventoryPanel")
    var preference: OptionButton = inventory.get_node("%AutoEquipStrategy")
    for enabled in [false, true]:
        var mode := 0 if enabled else 1
        auto_equip.select(mode)
        auto_equip.item_selected.emit(mode)
        await settle()
        require(gameplay.get_node("Choices/UnidentifiedMagic").visible == enabled,
            "The unidentified magic option follows Auto-equip")
        member.emit_signal("opened")
        await settle()
        await press("TownSheet/Inventory")
        require(inventory.visible and preference.is_visible_in_tree() == enabled,
            "The inventory strategy follows Auto-equip")
        if enabled:
            require(preference.selected == 0, "A member starts on Maximize defense")
            preference.select(1)
            preference.item_selected.emit(1)
            await settle()
        await press("CampaignTown/InventoryPanel/%Close")
        await press("TownSheet/Close")

    member.emit_signal("opened")
    await settle()
    await press("TownSheet/Inventory")
    require(preference.selected == 1, "The member keeps Maximize damage")
    preference.select(0)
    preference.item_selected.emit(0)
    await settle()
    await press("CampaignTown/InventoryPanel/%Close")
    await press("TownSheet/Close")

# Steps into the trolls' room and reads its story until the close-up plays.
func reach_close_up() -> void:
    require(not town().get_node("%Forward").disabled, "The party can reach the trolls")
    EXPLORATION_INPUT.tap(root, KEY_UP)
    await settle()
    for step in range(60):
        await settle(10)
        if in_combat() or (town().get_node("%Continue").disabled and town().tour_visuals().has("picture")): return
        var continue_button: Button = town().get_node("%Continue")
        if not continue_button.disabled: continue_button.pressed.emit()
    require(false, "The trolls' close-up plays: " + dialogue())

# Ends every party turn until the trolls win. The fight plays at eight times
# speed, as the play-through check plays it, so a monster acts about every five
# frames. Each fight has its own dice: the limit leaves room for some 6,000 acts.
func lose_the_fight() -> void:
    var combat: Control = current_scene.get_node("CampaignCombat")
    combat.set_process(true)
    Engine.time_scale = 8.0
    var give_up := Engine.get_process_frames() + 30000
    while Engine.get_process_frames() < give_up:
        await settle(2)
        if combat.get_node("StatusStack/Turn").text.contains(tr("Party incapacitated / defeat")):
            Engine.time_scale = 1.0
            return
        for name in ["%Decline", "%End"]:
            var b: Button = combat.get_node(name)
            if b.is_visible_in_tree() and not b.disabled:
                b.pressed.emit(); break
    require(false, "The trolls defeat a party that only ends its turns")

# The 3D view art setting (#274): the Slums' walls switch to the original art
# at once when the in-game menu sets Original, and back.
func check_wall_art() -> void:
    var art: OptionButton = current_scene.get_node("GameMenu/Options/Interface/Page/Choices/WallArt")
    var fresh: PackedByteArray = town().tour_visuals()["wall_image"].get_data()
    art.select(1); art.item_selected.emit(1); await settle()
    var old: PackedByteArray = town().tour_visuals()["wall_image"].get_data()
    require(old != fresh, "Original 3D view art redraws the walls at once")
    art.select(0); art.item_selected.emit(0); await settle()
    require(town().tour_visuals()["wall_image"].get_data() == fresh, "New 3D view art comes back at once")

# The Combat art setting (#274): the trolls stand in their new art, switch to
# their original icons at once when the in-game menu sets Original, and back.
func check_combat_art() -> void:
    var combat: Node = current_scene.get_node("CampaignCombat")
    var art: OptionButton = current_scene.get_node("GameMenu/Options/Interface/Page/Choices/CombatArt")
    require(not combat.enemy_sprite_widths().is_empty() and combat.enemy_sprite_widths().all(func(w): return w == 128), "The trolls stand in their new art: " + str(combat.enemy_sprite_widths()))
    art.select(1); art.item_selected.emit(1); await settle()
    require(combat.enemy_sprite_widths().all(func(w): return w > 0 and w < 128), "Original combat art shows the trolls' original icons at once: " + str(combat.enemy_sprite_widths()))
    art.select(0); art.item_selected.emit(0); await settle()
    require(combat.enemy_sprite_widths().all(func(w): return w == 128), "New combat art comes back at once")

func check_starting_ranks() -> void:
    var combat: Control = current_scene.get_node("CampaignCombat")
    combat.set_process(false)
    var roster: ScrollContainer = combat.get_node("PartyRowsBounds")
    var cards := roster.get_node("Cards").get_children().filter(func(node: Node) -> bool:
        return node is Button and node.visible)
    var split := ceili(cards.size() / 2.0)
    require(cards.size() == 6, "The north-facing encounter starts with six characters")
    for rank in [cards.slice(0, split), cards.slice(split)]:
        rank.sort_custom(func(a: Button, b: Button) -> bool: return a.position.y < b.position.y)
        var previous := Vector2i(-1, -1)
        for card: Button in rank:
            card.pressed.emit()
            var square: Vector2i = combat.selected_character_cell()
            require(square.x > previous.x or (square.x == previous.x and square.y >= previous.y),
                "The roster follows the north-facing battlefield rank left to right: %s before %s" % [previous, square])
            previous = square

func check_combat_record() -> void:
    var combat: Control = current_scene.get_node("CampaignCombat")
    combat.set_process(false)
    var initiative: Window = combat.get_node("InitiativeChoice")
    while initiative.visible:
        initiative.get_node("Keep").pressed.emit()
        await settle()
    var roster: ScrollContainer = combat.get_node("PartyRowsBounds")
    var viewport := roster.get_global_rect().intersection(root.get_visible_rect())
    var card: Button
    var click_area := Rect2()
    # Only the acting member's inventory can change gear.
    var acting := "Member%d" % int(roster.get("_acting_slot"))
    for child in roster.get_node("Cards").get_children():
        if child is Button and child.is_visible_in_tree() and child.name != acting:
            var visible: Rect2 = child.get_global_rect().intersection(viewport)
            if visible.get_area() > click_area.get_area():
                click_area = visible
                card = child
    require(card != null and click_area.has_area(),
        "A combat card can be clicked inside the roster viewport: " + str(viewport))
    var slot := int(str(card.name).trim_prefix("Member"))
    var member_name: String = roster.get("_rows")[slot]["name"]
    for pressed in [true, false]:
        var mouse := InputEventMouseButton.new()
        mouse.button_index = MOUSE_BUTTON_LEFT
        mouse.pressed = pressed
        mouse.position = click_area.get_center()
        root.push_input(mouse, true)
    await settle()
    var record: Window = current_scene.get_node("TownSheet")
    require(record.visible and not combat.is_processing_input(), "A combat card opens its record and pauses input")
    require(record.get_node("Text").get_parsed_text().contains(member_name),
        "One left click opens the visible card's character")
    await press("TownSheet/Inventory")
    var inventory: Window = record.get_node("CombatInventory")
    var items: ItemList = inventory.get_node("Panel/%Items")
    require(inventory.visible and items.item_count > 0 and
        not inventory.get_node("Panel/%Equip").visible, "Combat inventory shows items with no equip controls")
    require(inventory.get_node("Panel/%Status").text == tr("Equipment can be changed only on this member's own turn."),
        "It says why another member's gear cannot be changed: " + inventory.get_node("Panel/%Status").text)
    inventory.call("close")
    await press("TownSheet/Close")
    require(combat.is_processing_input() and not combat.is_processing(), "Closing the record restores combat input and processing")

func outlined_cells(combat: Control, kind: String) -> Array:
    return combat.battlefield_visuals()["overlays"].filter(func(overlay: Dictionary) -> bool:
        return overlay["kind"] == kind).map(func(overlay: Dictionary) -> Vector2i:
        return overlay["cell"])

func check_turn_selection() -> void:
    var combat: Control = current_scene.get_node("CampaignCombat")
    var roster: ScrollContainer = combat.get_node("PartyRowsBounds")
    var end_turn: Button = combat.get_node("%End")
    combat.set_process(true)
    for frame in range(2400):
        if end_turn.is_visible_in_tree() and not end_turn.disabled:
            break
        await process_frame
    combat.set_process(false)
    require(end_turn.is_visible_in_tree() and not end_turn.disabled, "Reach a controlled party turn")
    var cards := roster.get_node("Cards").get_children().filter(func(node: Node) -> bool:
        return node is Button and node.visible and node.name != "Member%d" % int(roster.get("_acting_slot")))
    require(cards.size() >= 2, "There are other party members to inspect")
    var first: Button = cards[0]
    var second: Button = cards[1]
    first.pressed.emit()
    await settle()
    var first_cell: Vector2i = combat.selected_character_cell()
    require(outlined_cells(combat, "selected").has(first_cell) and
        first.theme_type_variation == &"SelectedMemberRow", "Selecting a party member outlines their square and card")
    second.pressed.emit()
    await settle()
    var second_cell: Vector2i = combat.selected_character_cell()
    require(second_cell != first_cell and outlined_cells(combat, "selected") == [second_cell] and
        first.theme_type_variation != &"SelectedMemberRow" and second.theme_type_variation == &"SelectedMemberRow",
        "Both selection outlines move to the newly selected party member")
    # Stop animation processing while ending turns so the enemy turn can be inspected before it acts.
    for attempt in range(8):
        var acting_slot: int = roster.get("_acting_slot")
        var card: Button = first if first.name != "Member%d" % acting_slot else second
        card.pressed.emit()
        await settle()
        await press("CampaignCombat/%End")
        var next_slot: int = roster.get("_acting_slot")
        require(outlined_cells(combat, "selected").is_empty() and
            (card.theme_type_variation != &"SelectedMemberRow" or card.name == "Member%d" % next_slot),
            "The inspected member's outline clears at the turn boundary")
        var active_cells := outlined_cells(combat, "acting")
        if next_slot < 0:
            require(active_cells.is_empty(), "The enemy turn has no acting party square")
            return
        require(next_slot != acting_slot and active_cells.has(combat.selected_character_cell()),
            "The acting square moves to the next party member")
    require(false, "Ending the party turns reaches an enemy turn")

func run_checks() -> void:
    require(not fixture.is_empty(), "--slums-fixture required")
    var path := slot_path(SLOT)
    DirAccess.make_dir_recursive_absolute(path.get_base_dir())
    for suffix in ["", ".bak"]:
        originals[path + suffix] = FileAccess.get_file_as_bytes(path + suffix) if FileAccess.file_exists(path + suffix) else null
    var f := FileAccess.open(path, FileAccess.WRITE); f.store_buffer(FileAccess.get_file_as_bytes(fixture)); f.close()
    root.gui_embed_subwindows = true
    TranslationServer.set_locale("en")
    change_scene_to_file("res://scenes/character_creation.tscn"); await settle()
    await press("Party")
    await press("PartyPanel/Load"); await open_slot(SLOT)
    await press("PartyPanel/ActionRow2/Explore")
    require(town().get_node("%Title").text == "Slums", "The title names the area: " + town().get_node("%Title").text)
    require(not dialogue().contains("Rolf"), "Exploring the Slums does not follow Rolf: " + dialogue())
    await check_leader()
    await check_auto_equip()
    await check_wall_art()
    write_troll_art()
    await reach_close_up()
    await check_close_up_art()
    remove_troll_art()
    await check_close_up_waits()
    var opening_log: String = current_scene.get_node("CampaignCombat/%Log").get_parsed_text()
    require(opening_log.contains("Opposition: "), "The combat pane shows the opening enemy count")
    check_starting_ranks()
    await check_combat_record()
    await check_combat_art()
    await check_turn_selection()
    await lose_the_fight()
    var log: String = current_scene.get_node("CampaignCombat/%Log").get_parsed_text()
    require(not log.contains(tr("A: next action | Space: use | Z: spell slot | Enter: end turn")), "A finished fight shows no key hints")
    require(not log.begins_with("Slums encounter"), "A finished campaign fight shows no developer label")
    restore_files()
    print("Slums encounter checks passed")
    quit(0)
