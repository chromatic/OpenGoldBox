extends "save_fixture.gd"

func _initialize() -> void:
    call_deferred("run_checks")

func run_checks() -> void:
    var scene := Node.new()
    root.add_child(scene)
    current_scene = scene
    var dialog := Window.new()
    dialog.name = "SaveSlots"
    scene.add_child(dialog)
    var slots := ItemList.new()
    slots.name = "Slots"
    dialog.add_child(slots)
    var status := Label.new()
    status.name = "Status"
    status.text = "Fixture list is empty"
    dialog.add_child(status)
    var error := await select_save_slot("Missing fixture")
    require(error.contains("Missing fixture") and error.contains(status.text),
        "Missing-slot report includes the requested name and dialog status")

    var directory := DirAccess.create_temp("opengold-save-fixture")
    var slot := directory.get_current_dir().path_join("campaign.ogs")
    for suffix in ["", ".bak"]:
        var path: String = slot + suffix
        var bytes := PackedByteArray([0, 128, 255, suffix.length()])
        var file := FileAccess.open(path, FileAccess.WRITE)
        file.store_buffer(bytes)
        file.close()
        originals[path] = FileAccess.get_file_as_bytes(path)
        file = FileAccess.open(path, FileAccess.WRITE)
        file.store_buffer(PackedByteArray([1]))
        file.close()
    restore_files()
    for suffix in ["", ".bak"]:
        require(FileAccess.get_file_as_bytes(slot + suffix) == PackedByteArray([0, 128, 255, suffix.length()]),
            "Restored original bytes for campaign.ogs" + suffix)
    print("Save fixture checks passed")
    quit()
