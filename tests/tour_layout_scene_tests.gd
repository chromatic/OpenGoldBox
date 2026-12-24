extends SceneTree

# The exploration screen's containers at each window size the game supports,
# exploring and shopping, and in each kind of prompt: nothing overlaps or leaves
# the window, the view keeps the original's 5:6 shape and the map is square.
const SIZES := [Vector2i(1120, 800), Vector2i(1440, 900), Vector2i(1600, 900), Vector2i(1600, 1000), Vector2i(1920, 1080)]

func _initialize() -> void:
    call_deferred("run_checks")

func fail(message: String) -> void:
    push_error(message)
    quit(1)

func rect(scene: Control, name: String) -> Rect2:
    return (scene.get_node("%" + name) as Control).get_global_rect()

func settle() -> void:
    for frame in range(3):
        await process_frame

func check_ranks(scene: Control) -> void:
    var rows: GridContainer = scene.get_node("%PartyList/Rows")
    var six_member_height := 0.0
    for count: int in [6, 8]:
        for index in range(8):
            (rows.get_node("Member%d" % index) as Button).visible = index < count
        scene.get_node("Layout").call("fit_party_columns")
        await settle()
        var readout: Label = scene.get_node("%Coordinates")
        var map := rect(scene, "MapBounds")
        var front: Label = rows.get_node("FrontRank")
        var rear: Label = rows.get_node("RearRank")
        var half := count >> 1
        var member_height: float = rows.get_node("Member0").get("_preferred_height")
        if count == 6:
            six_member_height = member_height
        elif not is_equal_approx(six_member_height, member_height):
            fail("The exploration roster must reserve two hireling slots")
            return
        if not front.visible or not rear.visible:
            fail("A populated party must label both ranks")
            return
        var top_card: Button = rows.get_node("Member0")
        if absf(readout.get_global_rect().position.y - front.get_global_rect().position.y) > 1.0 \
                or absf(map.position.y - top_card.get_global_rect().position.y) > 1.0:
            fail("Minimap %s and readout %s must align with card %s and heading %s" %
                [map, readout.get_global_rect(), top_card.get_global_rect(), front.get_global_rect()])
            return
        if rows.columns == 2:
            for index in range(half):
                var first: Button = rows.get_node("Member%d" % index)
                var second: Button = rows.get_node("Member%d" % (index + half))
                if first.position.x != front.position.x or second.position.x != rear.position.x \
                        or not is_equal_approx(first.position.y, second.position.y):
                    fail("Exploration cards read down the Front Rank, then down the Rear Rank")
                    return
        elif rear.get_index() != half + 1:
            fail("The narrow layout places the rear heading after the last front member")
            return
    for index in range(8):
        (rows.get_node("Member%d" % index) as Button).hide()

func run_checks() -> void:
    for dimensions in SIZES:
        root.size = dimensions
        var scene: Control = load("res://scenes/rolf_tour.tscn").instantiate()
        root.add_child(scene)
        await process_frame
        # The campaign host normally enables Menu on its embedded view.
        scene.get_node("%Menu").show()
        # Below zero it would draw under the character creator beneath the town.
        if (scene.get_node("Backdrop") as Control).z_index < 0:
            return fail("The town's backdrop draws under the screen it covers")
        var window := root.get_visible_rect()
        for shopping in [false, true]:
            scene.get_node("Layout").call("apply_layout", shopping)
            await settle()
            var view := rect(scene, "SceneBounds")
            var party := rect(scene, "PartyList")
            var map := rect(scene, "MapBounds")
            var dialogue := rect(scene, "DialogueBounds")
            if party.position.x < view.end.x or party.end.x > map.position.x:
                return fail("The party list covers the view or the map at %s" % dimensions)
            if dialogue.position.x < view.end.x or dialogue.position.y < maxf(party.end.y, map.end.y) \
                    or not is_equal_approx(dialogue.position.x, party.position.x) \
                    or not is_equal_approx(dialogue.end.x, map.end.x) or not window.encloses(dialogue):
                return fail("Dialogue must span the space below the roster and map at %s: %s" %
                    [dimensions, dialogue])
            if absf(view.size.x / view.size.y - 5.0 / 6.0) > 0.01 or absf(map.size.x - map.size.y) > 1.0:
                return fail("The view is not 5:6 or the map not square at %s: %s %s" % [dimensions, view, map])
            if absf(map.size.x - (scene.get_node("%MapBounds").get_parent() as Control).size.x) > 1.0:
                return fail("The map is not as wide as its column at %s" % dimensions)
            if (scene.get_node("%Footer") as Control).is_visible_in_tree():
                return fail("Ground exploration must not show the keyboard legend at %s" % dimensions)
            var toolbar := scene.get_node("%ExplorationActions")
            var turns := rect(scene, "Turns")
            var action_row := rect(scene, "ExplorationActions")
            var bottom_margin: int = scene.get_node("Layout").get_theme_constant("margin_bottom")
            if (scene.get_node("%Title") as Control).is_visible_in_tree() \
                    or turns.position.y < view.end.y - 1.0 or turns.end.y > action_row.position.y \
                    or absf(action_row.get_center().x - view.get_center().x) > 1.0 \
                    or absf(action_row.end.y - (window.end.y - bottom_margin)) > 1.0:
                return fail("Exploration controls must sit above the bottom edge below the 3D view: %s %s %s in %s" %
                    [view, turns, action_row, window])
            var preceding := Rect2()
            for action in ["Cast", "Search", "Look", "Camp", "Menu"]:
                if (scene.get_node("%" + action) as Button).get_parent() != toolbar:
                    return fail("%s is outside the exploration toolbar" % action)
                var bounds := rect(scene, action)
                if not window.encloses(bounds) or (preceding.has_area() and
                        (bounds.position.y < preceding.position.y or
                        (is_equal_approx(bounds.position.y, preceding.position.y) and
                        bounds.position.x < preceding.end.x))):
                    return fail("Exploration action %s precedes %s or leaves the window %s at %s: %s" %
                        [action, preceding, window, dimensions, bounds])
                preceding = bounds
            for name in ["Menu", "Continue", "Forward", "Right", "Inventory", "PartyList", "MapBounds"]:
                if not window.encloses(rect(scene, name)):
                    return fail("%s leaves the window at %s (shopping %s)" % [name, dimensions, shopping])
        await check_ranks(scene)
        var box: Node = scene.get_node("%DialogueBounds")
        var choices: ItemList = scene.get_node("%Choices")
        choices.visible = true
        for state in ["shopping", "multiple"]:
            box.call("show_mode", state)
            await settle()
            var text_rect := rect(scene, "Dialogue")
            var choices_rect := rect(scene, "Choices")
            var go := rect(scene, "Continue")
            if text_rect.end.y > choices_rect.position.y or not window.encloses(choices_rect) \
                    or text_rect.position.x != choices_rect.position.x or choices_rect.intersects(go):
                return fail("Tour %s layout overlaps or leaves the viewport at %s" % [state, dimensions])
            # A menu's list runs down beside Continue; a shop's list sits above the buttons.
            if (state == "multiple") != (choices_rect.end.x <= go.position.x):
                return fail("Tour %s puts its list in the wrong place at %s" % [state, dimensions])
        var inventory := scene.get_node("InventoryPanel") as Control
        inventory.show()
        inventory.get_node("%OriginalActions").show()
        await settle()
        var previous := Rect2()
        for control in ["Halve", "Join", "Trade"]:
            var button := inventory.get_node("%" + control) as Button
            var bounds := button.get_global_rect()
            if button.focus_mode == Control.FOCUS_NONE or not window.encloses(bounds) or previous.intersects(bounds):
                return fail("The inventory's %s control is unreachable at %s" % [control, dimensions])
            previous = bounds
        if not inventory.get_node("%Trade") is MenuButton:
            return fail("Trade needs its recipient menu")
        if dimensions == Vector2i(1120, 800):
            inventory.hide()
            var display := root.get_node("DisplayLayout")
            display.set_text_size(200)
            await settle()
            var controls: Rect2 = scene.get_node("%ExplorationActions").get_global_rect()
            for name in ["Cast", "Search", "Look", "Camp", "Menu"]:
                if not scene.get_node("%" + name).is_visible_in_tree() or not controls.grow(1).encloses(rect(scene, name)) \
                        or not root.get_visible_rect().encloses(rect(scene, name)):
                    return fail("%s is clipped at 200%%: %s in %s, window %s" % [
                        name, rect(scene, name), controls, root.get_visible_rect()])
            display.set_text_size(100)
            await settle()
        scene.queue_free()
        await process_frame
    print("Tour layout scene passed")
    quit(0)
