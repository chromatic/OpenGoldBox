extends "goblin_bow_view_tests.gd"
# The character record opened during a fight (#1259) tells the fight's state of
# the member, which the campaign takes over only as the fight ends: fights on
# in the Slums until one of the wounded falls, and opens that member's record.


# The first member who can no longer act, by slot; -1 while all stand.
func fallen(rows: Array) -> int:
    for slot in rows.size():
        if not rows[slot].is_empty() and rows[slot]["hp"] <= 0:
            return slot
    return -1


func fight_until_one_falls(combat: Control) -> int:
    var sidebar: ScrollContainer = combat.get_node("PartyRowsBounds")
    combat.get_node("%QuickAll").pressed.emit()
    for frame in range(12000):
        await process_frame
        require(fighting(), "A member falls before the fight ends")
        var slot := fallen(sidebar.get("_rows"))
        if slot >= 0:
            return slot
    require(false, "A member falls")
    return -1


func run_checks() -> void:
    root.size = Vector2i(1600, 1000)
    root.gui_embed_subwindows = true
    var combat := await enter_room("wounded")
    var slot := await fight_until_one_falls(combat)
    var sidebar: ScrollContainer = combat.get_node("PartyRowsBounds")
    sidebar.member_opened.emit(slot)
    var card: Dictionary = sidebar.get("_rows")[slot]
    await settle()
    var record: Window = current_scene.get_node("TownSheet")
    require(record.visible and fighting(), "The record opens during the fight")
    var told: String = record.get_node("Sheet").sheet_text()
    var dead: bool = card["status"][0] == "Dead"
    require(told.contains("DEAD" if dead else "UNCONSCIOUS") and told.contains("Hit points %d / %d" % [card["hp"], card["maximum"]]),
        "The record of %s, who has fallen: %s\n%s" % [card["name"], card["status"], told])
    for effect: String in card["status"].slice(1):
        require(told.contains(effect), "The record tells what the card does, %s:\n%s" % [effect, told])
    print("Fight record passed: the fallen member's record tells the fight's state.")
    quit(0)
