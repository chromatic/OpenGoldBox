extends "quick_save_tests.gd"

const ALLY := Vector2i(2, 2)
var fixtures := ""

func choose_cast(fight: Control, label: String) -> void:
    fight.get_node("%Cast").pressed.emit()
    var dialog: Window = fight.get_node("CombatChoices")
    var choices: ItemList = dialog.get_node("%Choices")
    require(dialog.visible, "Cast opens its list")
    for row in range(choices.item_count):
        if choices.get_item_text(row) == label and not choices.is_item_disabled(row):
            choices.item_activated.emit(row)
            await settle()
            return
    require(false, "Cast offers " + label)

func cast_at_ally(fight: Control, spell: String) -> void:
    await choose_cast(fight, spell)
    for frame in range(200):
        var visuals: Dictionary = fight.battlefield_visuals()
        if visuals["overlays"].has({"cell": ALLY, "kind": "target"}):
            return
        var end_turn: Button = fight.get_node("%End")
        if end_turn.is_visible_in_tree() and not end_turn.disabled:
            end_turn.pressed.emit()
        await process_frame
    require(false, "The spell reaches the adjacent ally")

func click_ally(fight: Control) -> void:
    fight.get_node("CombatLayout").center_on(ALLY, fight.battlefield_visuals()["zoom"])
    await settle()
    var canvas: Control = fight.get_node("BattlefieldScroll/Canvas")
    for down in [true, false]:
        var click := InputEventMouseButton.new()
        click.button_index = MOUSE_BUTTON_LEFT
        click.pressed = down
        click.position = canvas.get_global_transform_with_canvas() * ((Vector2(ALLY) + Vector2(0.5, 0.5)) * fight.cell_pixels())
        root.push_input(click, true)
    await settle()

func assert_aborted(fight: Control, spell: String) -> void:
    var log: String = fight.get_node("%Log").get_parsed_text()
    var visuals: Dictionary = fight.battlefield_visuals()
    var ally: Array = visuals["actors"].filter(func(actor): return actor.cell == ALLY)
    require(log.contains("Caster aborts the spell.") and not log.contains("Caster casts " + spell),
        "Declining the ally target aborts " + spell + ": " + log)
    require(not fight.get_node("AttackAlly").visible and
        not visuals["overlays"].has({"cell": ALLY, "kind": "target"}) and
        visuals["spell_effects"].is_empty() and ally.size() == 1 and ally[0].party and
        ally[0].hit_points == 40 and ally[0].conscious and
        not fight.get_node("StatusStack/Roster").get_parsed_text().contains("Blind"),
        "The dialog and targeting close, with the ally unharmed, unblinded, and still friendly")

func run_checks() -> void:
    root.gui_embed_subwindows = true
    Engine.time_scale = 8
    for arg in OS.get_cmdline_user_args():
        if arg.begins_with("--original-fixtures="):
            fixtures = arg.trim_prefix("--original-fixtures=")
    change_scene_to_file("res://scenes/startup.tscn")
    await settle()
    await reach_exploring()
    await reach_saving()
    current_scene.call("start_check_fight")
    await settle()
    var fight: Control = current_scene.get_node("CampaignCombat")
    for spell in ["Burning Hands", "Cause Blindness"]:
        var checkpoint: String = fixtures.path_join("ally_" + spell.replace(" ", "_") + ".save")
        for dismissal in ["cancel", "escape", "window", "abort"]:
            require(fight.load_original_check(checkpoint, 0), "Load the " + spell + " fight")
            await settle()
            await cast_at_ally(fight, spell)
            if dismissal == "abort":
                await choose_cast(fight, "Abort the spell")
            else:
                await click_ally(fight)
                var warning: Window = fight.get_node("AttackAlly")
                require(warning.visible, spell + " asks before attacking an ally")
                if dismissal == "cancel":
                    warning.get_node("Spare").pressed.emit()
                elif dismissal == "escape":
                    await key(KEY_ESCAPE)
                else:
                    warning.close_requested.emit()
                await settle()
            assert_aborted(fight, spell)
    require(fight.load_original_check(fixtures.path_join("ally_Burning_Hands.save"), 0),
        "Reload the ordinary ally attack and confirmed spell case")
    await settle()
    fight.get_node("Melee").pressed.emit()
    await click_ally(fight)
    var warning: Window = fight.get_node("AttackAlly")
    require(warning.visible, "A physical attack still asks before striking the ally")
    warning.get_node("Spare").pressed.emit()
    await settle()
    var log: RichTextLabel = fight.get_node("%Log")
    require(not warning.visible and not log.get_parsed_text().contains("aborts the spell") and
        fight.get_node("%Cast").visible, "Canceling a physical attack leaves the caster's ordinary turn")
    await cast_at_ally(fight, "Burning Hands")
    await click_ally(fight)
    require(warning.visible, "The chosen spell target asks for confirmation again")
    warning.get_node("Attack").pressed.emit()
    await settle()
    require(log.get_parsed_text().contains("Caster casts Burning Hands.") and
        log.get_parsed_text().contains("Friend takes"), "Confirming Attack still resolves the hostile spell")
    print("Hostile spell cancellation passed")
    quit(0)
