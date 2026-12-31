extends Panel

signal section_selected(index: int)

const MARGIN := 20.0
const GAP := 12.0
const AUDIO := 2
const DISPLAY := 3
const FIRST_GAME := 4

var _game_tabs := {}


func _ready() -> void:
    resized.connect(_layout)
    visibility_changed.connect(_layout)
    theme_changed.connect(_layout, CONNECT_DEFERRED)
    for control in [$Header, $Tabs/Row, $Close, $Gameplay/Defaults, $Gameplay/Note]:
        control.minimum_size_changed.connect(_layout, CONNECT_DEFERRED)
    $Gameplay/Defaults.visibility_changed.connect(_layout)
    $Tabs/Row/GameplayTab.pressed.connect(section_selected.emit.bind(0))
    $Tabs/Row/InterfaceTab.pressed.connect(section_selected.emit.bind(1))
    $Tabs/Row/GameplayTab.set_meta("section", 0)
    $Tabs/Row/InterfaceTab.set_meta("section", 1)


func configure_game_tabs(games: Dictionary) -> void:
    _game_tabs = games
    refresh_available_tabs()


func refresh_available_tabs() -> void:
    for child in $Tabs/Row.get_children().slice(2):
        $Tabs/Row.remove_child(child)
        child.queue_free()
    if $Audio/Page.get_child_count() > 0:
        _add_tab("Audio", tr("Audio"), AUDIO)
    if $Display/Page.get_child_count() > 0:
        _add_tab("Display", tr("Display"), DISPLAY)
    for folder: String in _game_tabs:
        var info: Dictionary = _game_tabs[folder]
        if info["rows"] > 0:
            _add_tab(folder, info["title"], info["section"])


func _add_tab(id: String, title: String, section: int) -> void:
    var tab := Button.new()
    tab.name = id + "Tab"
    tab.text = title
    tab.toggle_mode = true
    tab.custom_minimum_size = Vector2(0, 44)
    tab.set_meta("section", section)
    tab.pressed.connect(section_selected.emit.bind(section))
    $Tabs/Row.add_child(tab)


func select_section(section: int) -> void:
    $Gameplay.visible = section == 0 or section >= FIRST_GAME
    $Interface.visible = section == 1
    $Audio.visible = section == AUDIO
    $Display.visible = section == DISPLAY
    for tab: Button in $Tabs/Row.get_children():
        tab.set_pressed_no_signal(tab.get_meta("section") == section)
    $Gameplay/Scroll.scroll_vertical = 0
    _layout()


func focus_gameplay() -> void:
    $Tabs.scroll_horizontal = 0
    focus_section(0)


func focus_section(section: int) -> void:
    for tab: Button in $Tabs/Row.get_children():
        if tab.get_meta("section") == section:
            tab.grab_focus()
            return


func _layout() -> void:
    if not is_inside_tree() or not is_visible_in_tree():
        return
    $Header.reset_size()
    $Header.position = Vector2(MARGIN, MARGIN)
    var tabs_top: float = $Header.position.y + $Header.size.y + GAP
    var bar_height: float = $Tabs.get_h_scroll_bar().get_combined_minimum_size().y
    $Tabs.position = Vector2(MARGIN, tabs_top)
    $Tabs.size = Vector2(size.x - 2.0 * MARGIN, $Tabs/Row.get_combined_minimum_size().y + bar_height + 2.0)
    var body_top: float = tabs_top + $Tabs.size.y + GAP

    var back: Button = $Close
    back.size = back.get_combined_minimum_size().max(Vector2(180, 44))
    back.position = size - Vector2(MARGIN, MARGIN) - back.size
    for page in [$Interface, $Audio, $Display]:
        page.offset_top = body_top
        page.offset_bottom = back.position.y - size.y - GAP

    var defaults: Button = $Gameplay/Defaults
    defaults.size = defaults.get_combined_minimum_size().max(Vector2(200, 44))
    defaults.position = Vector2(back.position.x - GAP - defaults.size.x, size.y - MARGIN - defaults.size.y)
    var note: Label = $Gameplay/Note
    var left_button := defaults.position if defaults.visible else back.position
    note.size.x = maxf(1, left_button.x - GAP - MARGIN)
    note.size.y = note.get_combined_minimum_size().y
    note.position = Vector2(MARGIN, size.y - MARGIN - note.size.y)
    var footer_top := minf(left_button.y, back.position.y)
    if note.visible:
        footer_top = minf(footer_top, note.position.y)
    $Gameplay/Scroll.offset_top = body_top
    $Gameplay/Scroll.offset_bottom = footer_top - size.y - GAP
