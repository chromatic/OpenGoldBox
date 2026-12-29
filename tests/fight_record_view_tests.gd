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


# The fight's cards are the party screen's own (#1260), with the fight's facts.
func check_shared_card(combat: Control) -> void:
    var roster: ItemList = current_scene.get_node("PartyPanel/Roster")
    var exploration: Control = current_scene.get_node("CampaignTown")
    for slot in roster.item_count:
        var here: Button = combat.get_node("PartyRowsBounds/Cards/Member%d" % slot)
        var there: Button = roster.call("card_at", slot)
        var exploring: Button = exploration.get_node("%%PartyList/Rows/Member%d" % slot)
        require(here.get_script() == there.get_script() and here.get_script() == exploring.get_script(),
            "Combat, exploration and character creation use the same card")
        require(here.portrait_rect().size == Vector2(120, 120)
                and here.portrait_rect() == there.portrait_rect()
                and here.portrait_rect() == exploring.portrait_rect(),
            "All three screens keep the exploration portrait dimensions")
        for fact in ["name", "identity", "weapon", "armor"]:
            require(here.get("_card")[fact] == there.get("_card")[fact], "Member %d has the same %s" % [slot, fact])


func run_checks() -> void:
    root.size = Vector2i(1600, 1000)
    root.gui_embed_subwindows = true
    var combat := await enter_room("wounded")
    check_shared_card(combat)
    var slot := await fight_until_one_falls(combat)
    var sidebar: ScrollContainer = combat.get_node("PartyRowsBounds")
    sidebar.member_opened.emit(slot)
    var card: Dictionary = sidebar.get("_rows")[slot]
    var fallen_card: Button = sidebar.get_node("Cards/Member%d" % slot)
    var status: Label = fallen_card.get_node("Status")
    var armor: Label = fallen_card.get_node("Armor")
    require(fallen_card.get_node("Name").text == card["name"]
            and armor.get_visible_line_count() == 1 and status.get_visible_line_count() == 1
            and status.text.begins_with(card["status"][0]) and status.position.y >= armor.get_rect().end.y,
        "A fallen character in Quick combat has their condition on line four")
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
