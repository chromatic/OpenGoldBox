extends SceneTree
# An enemy archer of the original rules (#1254): each of its arrows is seen and
# heard leaving the bow, and what it does shows and sounds as it arrives. The
# fights are original_combat_tests's; fixed frames keep the flights in step.
const HERO := Vector2i(2, 2)
const GOBLIN := Vector2i(6, 2)

var fixtures := ""

func _initialize() -> void:
    for arg in OS.get_cmdline_user_args():
        if arg.begins_with("--original-fixtures="): fixtures = arg.trim_prefix("--original-fixtures=")
    call_deferred("run_checks")

func require(condition: bool, message: String) -> void:
    if not condition:
        push_error(message)
        quit(1)
        assert(condition, message)

func settle(frames := 4) -> void:
    for frame in range(frames): await process_frame

func log_text() -> String:
    return current_scene.get_node("%Log").get_parsed_text()

func actor_at(cell: Vector2i) -> Dictionary:
    for actor in current_scene.battlefield_visuals()["actors"]:
        if actor.cell == cell: return actor
    return {}

func from_archer_to_member(flight: Dictionary) -> bool:
    return flight.missile == "arrow" and flight.from == Vector2(GOBLIN) + Vector2.ONE / 2 and \
        flight.target == Vector2(HERO) + Vector2.ONE / 2

# What the player has heard since the last call, by its node.
func heard(player: String) -> PackedByteArray:
    var audio: AudioStreamPlayer = current_scene.get_node(player)
    var data := (audio.stream as AudioStreamWAV).data if audio.stream is AudioStreamWAV else PackedByteArray()
    audio.stream = null
    return data

# Plays the archer's turn. Each arrow gives what showed and sounded at its
# release, just before its contact and at it.
func shoot(outcome: String) -> Array[Dictionary]:
    var combat := current_scene
    require(combat.load_original_check(fixtures.path_join("enemy_bow_%s.save" % outcome), 0), "Load " + outcome)
    combat.get_node("CombatLayout").call("center_on", Vector2i(4, 2), 1.0)
    for player in ["AttackAudio", "EffectAudio", "DeathAudio"]: heard(player)
    require(not actor_at(GOBLIN)["acting"], outcome + ": the archer waits in its ready pose")
    var arrows: Array[Dictionary] = []
    var before := {}
    for frame in range(600):
        await process_frame
        var release := heard("AttackAudio")
        var contact := heard("EffectAudio")
        var fall := heard("DeathAudio")
        var hero := actor_at(HERO)
        var now := {"hit_points": hero.get("hit_points"), "skull": hero.has("skull"), "log": log_text()}
        if not arrows.is_empty() and not arrows[-1].has("after") and (not contact.is_empty() or now["log"] != before["log"]):
            arrows[-1].merge({"before": before, "after": now, "contact": contact, "fall": fall})
        else:
            require(contact.is_empty() and fall.is_empty() and (before.is_empty() or now == before or
                (not arrows.is_empty() and arrows[-1].has("after"))),
                "%s: nothing shows or sounds but at a contact: %s, then %s" % [outcome, before, now])
        if not release.is_empty():
            var flights: Array = combat.missiles_in_flight()
            require(flights.any(from_archer_to_member),
                outcome + ": the arrow heard flies from the archer to the member: " + str(flights))
            require(actor_at(GOBLIN)["acting"], outcome + ": the archer takes its firing pose")
            arrows.append({"release": release})
        before = now
        if not arrows.is_empty() and arrows[-1].has("after") and combat.missiles_in_flight().is_empty(): break
    for arrow in arrows: require(arrow.has("after"), outcome + ": every arrow arrives")
    return arrows

func check_miss() -> PackedByteArray:
    var arrows := await shoot("miss")
    require(arrows.size() == 2, "Both arrows of a volley that misses are seen and heard: %d" % arrows.size())
    for arrow in arrows:
        require(arrow["release"] == arrows[0]["release"], "Each arrow has the bow's sound")
        require(arrow["contact"].is_empty() and arrow["fall"].is_empty(), "A miss has no sound of a hit")
        require(arrow["after"]["hit_points"] == 10 and not arrow["after"]["skull"], "A miss does nothing")
    require(log_text().count("Goblin misses Hero.") == 2, "Both misses are told")
    return arrows[0]["release"]

func check_hits(outcome: String, hit_points: Array, release: PackedByteArray) -> void:
    var falls := outcome != "stands"
    var arrows := await shoot(outcome)
    require(arrows.size() == hit_points.size(), "%s: arrows seen: %d" % [outcome, arrows.size()])
    var left := 10
    for index in range(arrows.size()):
        var arrow := arrows[index]
        require(arrow["release"] == release, outcome + ": the bow is heard")
        require(not arrow["contact"].is_empty() and arrow["contact"] != release, outcome + ": the hit is heard at contact")
        require(arrow["before"]["hit_points"] == left and not arrow["before"]["skull"],
            "%s: nothing is lost before contact: %s" % [outcome, arrow["before"]])
        left = hit_points[index]
        var announced := index if falls else index + 1
        require(arrow["after"]["hit_points"] == left and arrow["after"]["log"].count("Goblin hits Hero") == announced,
            "%s: contact takes the Hit Points and waits for a defeat cue before the notice: %s" % [outcome, arrow["after"]])
        require(arrow["after"]["skull"] == falls and arrow["fall"].is_empty() != falls,
            "%s: the skull and the fall come with the contact that fells" % outcome)
    if falls:
        await settle(72)
        require(not actor_at(HERO).has("skull") and log_text().count("Goblin hits Hero") == hit_points.size(),
            outcome + ": the final hit is announced once the skull disappears")

func run_checks() -> void:
    root.size = Vector2i(1600, 1000)
    var preferences := ConfigFile.new()
    var path := OS.get_environment("OPENGOLD_SETTINGS_FILE")
    preferences.load(path)
    preferences.set_value("combat", "combat_zoom", 100)
    require(preferences.save(path) == OK, "Write the isolated zoom")
    change_scene_to_file("res://scenes/combat_demo.tscn")
    await settle(8)
    var release := await check_miss()
    await check_hits("stands", [6, 2], release)
    await check_hits("downs", [-5], release)
    require(log_text().contains("Hero is dying."), "The member felled survives: " + log_text())
    await check_hits("kills", [0], release)
    print("Enemy bow shots passed: each arrow is seen and heard, and its hit, Hit Points, skull and sound come at contact.")
    quit(0)
