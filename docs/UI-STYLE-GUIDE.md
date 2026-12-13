# OpenGoldBox UI style guide

[Screen examples](#screen-examples) · [Controls](#choose-the-control) · [Scores](#scores-and-their-effects) · [Layout](#layout-patterns) · [Theme](#visual-standards) · [Interaction](#interaction-and-feedback) · [Review](#review-at-playing-size)

**The player should be able to identify the choice, see what matters, act on the right target and recognize the result.** Give equal attention to the information and the way it reads on screen.

Start with the [screen worksheet](UI-DESIGN.md#screen-worksheet). Name the game, ruleset, actor and decision. List every legal action, including movement, shortcuts, cancellation and recovery. For each one, identify the target, facts needed together, cost and result. Then choose a pattern below.

Apply two tests to **every** element, including inherited ones.

1. **Relevance.** Describe a plausible decision or error that changes if this element disappears. Move occasional detail to inspection. Remove repetition that serves no purpose.
2. **Presentation.** Point to the target, action and consequence in the rendered screen. If another target looks equally plausible, or the consequence requires a tooltip, revise the grouping.

## Screen examples

These are observations from existing captures at **1120 × 800**. Links lead to the corresponding project files. The recommendations describe how to reuse or improve a pattern. The illustrations below are design examples. They do not establish shipped behavior.

| Screen and decision | Keep | Avoid and why |
|---|---|---|
| [Game picker](../src/OpenGoldBox/godot/scenes/control_templates/game_picker_button.tscn) · Spanish, 200% · choose a game | Gold series headings distinguish groups from the full-width game buttons. The outline makes keyboard focus visible on **Atrás**. | The title meets the first button at the top edge. Reserve title space using the scaled line height and scroll the choices inside it. |
| [Slums exploration](../src/OpenGoldBox/godot/scenes/rolf_tour.tscn) · English · orient the party | The map marker shows direction. Portraits tie character identity to HP and AC. Commands show their keys. | “Slums” appears in several regions while a class ends at “Figh”. Keep one reliable location reference and give essential roster text enough width. |
| [Slums encounter](../src/OpenGoldBox/godot/scenes/tour_dialogue_box.gd) · Spanish, 200% · read and continue | Movement is visibly paused. **Continue** has an explicit Enter shortcut. A small encounter image supplies context. | The visible passage ends after “SOME HOBGOBLINS ARE”. Give the passage room to convey the situation before the player advances. |
| [Original Attributes](../tests/original_creation_view_tests.gd) · English · keep or reroll | All six scores and **Roll again** are available together. | Avoid a thin strip of staggered values beside an empty panel. Align the scores and use adjacent space for verified effects. |
| [SRD Class](../src/OpenGoldBox/godot/scenes/character_creation.tscn) · English · select a starting class | Eligible choices stand out. The explanation identifies **Back** as the way to change earlier choices. | A general explanation below a deep list leaves the reason for a particular class unclear. Show the unmet requirement by the choice when the rules provide it. |
| [Campaign combat](../src/OpenGoldBox/godot/scenes/combat_demo.tscn) · Spanish, 200% · choose the next move | The battlefield remains prominent. The selected square is outlined and the instruction identifies the current mode. | A party description splits “Femenino” across lines. Separators occupy whole lines and the next command row is partly visible. Prioritize tactical facts and scroll complete, reachable controls into view. |
| [Empty party](../src/OpenGoldBox/godot/scenes/party_panel.tscn) · English · get started | The text explains creation and adding a character as separate steps. | An empty roster separates the guidance from the start of the task. Put the first available action with the guidance where the first row would appear. |

## Choose the control

Use familiar PC controls. Preserve their recognizable shape, target, focus and behavior when applying the game theme. The Godot types below are starting points for the interaction.

| Player intent | Pattern and anatomy | Common mistake |
|---|---|---|
| Execute one command | `Button` with a verb and any active shortcut, e.g. **Look [L]**. The padded face is one target. | Plain text that looks like a heading, or an icon whose action requires guessing. |
| Enter a name | Persistent label beside `LineEdit`. Keep the entered value visible through validation. | Placeholder as the only label, or a failed submission clearing other fields. |
| Adjust one number | `SpinBox` with the value and stacked arrows inside one boundary. See [score controls](#scores-and-their-effects). | Arrows floating near several numbers or a read-only score drawn as an input. |
| Choose one setting | `OptionButton` showing the current value. Use an exposed single-selection list when comparison matters. | Independent checkboxes for mutually exclusive choices. |
| Toggle an independent setting | `CheckBox` with a clickable label. Show a check mark and preserve it when focus moves. | Color alone to indicate on or off. |
| Select one of many objects | `ItemList` or selectable rows with a persistent selection. Put the item's commands and status beside or below the list. | Choosing a row immediately consumes or drops the item. |
| Choose a command recipient | A named target field or a `MenuButton` such as **Trade** with recipient choices. Keep the source and object visible. | A generic confirmation that leaves the recipient implicit. |
| Monitor a quantity | A labeled bar for proportion, aligned numbers for exact comparisons. Give text equivalents for important states. | Using bar length alone when a player needs the exact cost or remaining amount. |
| Read or inspect | `Label` for a fact, `RichTextLabel` for a passage, tooltip for supplementary detail accessible on focus too. | Disabled buttons as labels or hover-only explanations of essential rules. |

See [Options](../src/OpenGoldBox/godot/scenes/game_menu.tscn) for the distinction between **Difficulty** (`OptionButton`) and **Combat speed** (`SpinBox`), and [Inventory](../src/OpenGoldBox/godot/scenes/tour_inventory_panel.tscn) for a list with contextual commands.

## Scores and their effects

### Put the stepper on the value it changes

For an adjustable score, **attach ▲ above ▼ to the right edge of the final value**. Keep the rolled value visibly read-only. Size the field for its widest legal representation. Give each arrow a separate, comfortably clickable half of the field height. Enlarge the field if the targets are too small.

![Detached arrows leave two plausible targets. The preferred row attaches the stacked arrows directly to Final.](ui-examples/score-control.svg)

This illustrates the **proposed point-spending interaction** for a male human Fighter in Pool of Radiance. One step adds 20 percentile points to 18/76, producing 18/96. The next reaches 18/00. Keep exceptional Strength together as one formatted value. A standard decimal input cannot express that rule. Use the familiar stepper appearance while leaving legal changes and formatting to the game.

- **Local change.** Clicking an arrow or using Up/Down on the focused control takes one legal step. Keep the row and focus steady. Disable unavailable directions. A stepper does not imply unrestricted typing.
- **Shared budget.** Place **Roll again** at the far left of its row, followed by the attribute total and points left. The button needs no explanatory label. Distinguish points available to spend from points still required to deduct. Update the score, budget and affected results together.
- **Scope.** The [current Original flow](../src/OpenGold.Core/src/character_creator.cpp) rolls in place. A player can keep the roll or roll again. The [SRD flow](../src/OpenGoldBox/character_creation_view.cpp) supports assigning and swapping rolled totals. Preserve each flow and its own limits. The illustration adds no controls to Buck Rogers.

### Make the effect legible

A player deciding whether to keep a human thief's Dexterity roll needs to see **which skills change and by how much**. Put the source over a column of signed adjustments. Label the unit. If final chances are also shown, give them a separate heading.

![Dexterity 18 adds 10 points to Pick Pockets, 15 to Open Locks, 5 to Find/Remove Traps, 10 to Move Silently and 10 to Hide in Shadows.](ui-examples/dexterity-effects.svg)

Design the comparison for **five** affected skills, then check one and zero. In OpenGoldBox's Pool of Radiance Original rules, Dexterity 16 gives only Open Locks +5 percentage points. At 15 there is no Dexterity adjustment. Keep the same type size and column positions. Collapse unused detail without moving the repeat action. A dwarf's starting Dexterity stops at 17, so use a human for the 18 example.

Check the [adjustment table](../src/OpenGold.Rules.Original/src/original_rules.cpp), [skill order](../src/OpenGold.Rules.Original/include/opengold/original_rules.h) and [documented correction at 16](CAMPAIGN-GUIDE.md#docs-original-rules-bugs-in-the-original). Isolate one input when checking causation. Omit age and starting gold from the attribute comparison. Grouping them with bonuses suggests a relationship the scores do not establish.

## Layout patterns

Use proximity to show ownership, alignment to support comparison and space to separate tasks. A local control belongs inside its row. A command for the entire selection belongs beside that selection. Navigation belongs at a stable edge of the step.

| Situation | Arrangement | Failure to watch for |
|---|---|---|
| Form or Options page | Label column, control column, short explanation directly below the relevant setting. Stack label over control when width runs out. | A wide gutter makes a control appear closer to the next label. |
| Comparison table or character sheet | Left-align labels, right-align comparable numbers, use consistent units and reserve room for signs. Separate permanent facts, adjustments and resulting totals. | A run of unrelated numbers wraps mid-pair. The reader must count across to match columns. |
| List with details | Keep the selection visible in the list. Put its description, applicable commands and result together. At narrow widths place detail below and retain the selected row in view. | A modal for every inspection forces repeated closing and loss of position. |
| Creation wizard | Give the current choice the main area. Keep progress subordinate and Back/Next together. Explain any loss before a reset. | **Start over** looks like ordinary navigation, or the entire step list pushes the current choice out of view. |
| Command bar | Group commands by target and frequency. Keep related controls together when wrapping. Separate irreversible actions from repeated ones. | Changing a selection moves a destructive command under the pointer. |
| Dialog | Reserve interruption for a decision that must be resolved before returning. Show the object, consequence, explicit action and safe exit. Fit the body to the content and keep actions reachable. | A fixed shell leaves blank space under the buttons while the body scrolls after a few lines. |

**Space has a job.** A gap can separate groups, hold a wider translated label or keep a button steady as data changes. A panel should enclose its contents. If an edge crosses a line of text or a vast unused region sits beside clipped values, inspect the parent bounds and column allocation before changing the font.

### Exploration and encounters

Keep the scene, map, roster and commands in predictable regions. Show direction on the map while it is readable. Preserve orientation when the map is hidden or a position preference calls for it. Provide a complete keyboard movement path. A partial set of mouse arrows can falsely suggest that other directions are unavailable.

When play switches to reading, prioritize the passage and responses. Reclaim room from inactive movement controls and repeated headings. Keep the relevant text visible with the decision. Distinguish advancing the passage from choosing a response. Respect the game's available history and journal behavior.

### Party and combat

- Use the [portrait row](../src/OpenGoldBox/godot/scenes/party_member_row.gd) to group identity, health and relevant conditions. Keep portraits visible while managing the party. A compact health bar supports scanning. Preserve exact HP when deciding whether to heal. Put AC and urgent conditions ahead of biographical detail during combat.
- Distinguish the leader, selected member, active combatant and recipient. An outline that moves with keyboard focus cannot carry all four meanings. Match the acting member to the battlefield marker.
- Walk through a turn with two adjacent enemies. In a move-to-attack mode, the chosen direction or square identifies the target. An undirected **Attack** leaves the choice unresolved. Make legal spell choices, targets and cancellation discoverable in the appropriate casting mode. Show the outcome in the log.
- Keep map zoom independent of text scale and roster length. Follow the [combat layout](../src/OpenGoldBox/godot/scenes/combat_layout.gd) and [display baseline](PROJECT-REFERENCE.md#docs-tech-display-baseline) when evaluating available space.

### Inventory, training and art

Use the [inventory list](../src/OpenGoldBox/godot/scenes/tour_inventory_panel.tscn) for repeated item decisions. Keep the owner, selected item, usable actions and any recipient identifiable together. Preserve identification limits. Never reveal a hidden property to make a comparison look complete.

Show the advancement choices the current title and rules actually offer. A level eligibility check needs the character, requirements, cost and resulting change where known. A lesson list belongs only to a flow with selectable lessons. Let long lists use the available height and scroll.

Use approved portraits, map tiles and encounter images at their intended proportions. Keep the screen usable with no illustration. Avoid designs that need a unique painting for every event, item or level. The [ship combat scene](../src/OpenGoldBox/godot/scenes/ship_combat.tscn) is a useful example of grouping an image with the ship identity, maneuver and range.

## Visual standards

Use the [shared Godot theme](../src/OpenGoldBox/godot/themes/opengold.tres) and [project theme guidance](PROJECT-REFERENCE.md#docs-ui_godot_themes). These values describe existing resources at base scale. Reuse the named variations so preferences and theme changes propagate.

| Element | Reference | Application |
|---|---|---|
| Surface | Background `#121A20`, panel `#1C272E`, separator `#415058` | Use a panel to contain a group. Prefer alignment and space to a border around every fact. |
| Hierarchy | Gold `#D7B479`, `LabelGoldText19` or `LabelGoldText27` | Reserve emphasis for meaningful groups and the current task. A heading earns space when it distinguishes adjacent content. |
| Body | `LabelText16`, `LabelText18`, `RichTextLabelDialogueText18` | Use the same font, weight and size for peer facts. Allow a second line for long labels. Never shrink one outlier to fit. |
| Spacing | `HBoxContainerGap6`, `VBoxContainerGap8`, `HBoxContainerGap16` and `HBoxContainerGap24` | Use the smaller gaps within groups and larger gaps between groups. Keep a stepper joined to its field. |
| Button | Normal face `#293D48`, text `#EEF4F7`, 2 px border, 4 px corner radius, 6 px horizontal and 4 px vertical content margins | Measure the translated label with the scaled font and include the margins. Preserve a distinct clickable boundary. |

![Theme examples of a normal, hovered, pressed, keyboard-focused and disabled button.](ui-examples/button-states.svg)

### Colors

Every color below is defined in [`opengold.tres`](../src/OpenGoldBox/godot/themes/opengold.tres). Refer to a color by its theme name, never by its hex value. Use each color only for the job listed. Do not add a color, change one or give one a new job without the project owner's approval. Hex values are sRGB. "@" gives the alpha when it is below 1.

Check contrast over the actual background, including the busiest artwork. Use a solid backing where text loses definition. Pair color with a sign, label, icon or shape. Reserve muted text for secondary information. A disabled action can be muted while its explanation stays readable.

#### Surfaces

| Color | Theme name | Used for |
|---|---|---|
| `#121A20` | `OpenGoldPalette/background`, `DialogSurface`, `StartupDialogSurface` | Screen and dialog background. |
| `#1C272E` | `OpenGoldPalette/panel` | Panel that contains a group. |
| `#1C262E`, border `#D7B479` 1 px | `PanelInventory` | Inventory, spell casting, game menu and ship combat panels. |
| `#202D34`, border `#405058` | `CreationChoices` | Character creation choice lists. |
| `#10171C`, border `#687D88` | `TargetPanel` | The `Targets` list in `character_creation.tscn`. |
| `#0C1217` | `LabBackdrop` | Level-up lab backdrop. |
| `#000000` | `BlackSurface` | Startup background and title screen, ship combat picture backing. |
| `#0F171F@0.97`, border `#7AA8AD` | `CombatHover` | Hover information on the combat screen. |
| `#0A0D14@0.96`, border `#B29966` | `ScreenshotNotice` | Screenshot notice. |
| `#000000@0.55` | `game_menu.tscn` (scene override) | Dimming behind the game menu. |
| `#415058` | `OpenGoldPalette/line` | Separator lines. |
| `#405058` | `OpenGoldPalette/creation_panel_border` | Creation panel borders. |
| `#10171C` | `OpenGoldPalette/creation_field` | Creation field background. Portrait backing in combat party rows. |
| `#687D88` | `OpenGoldPalette/creation_border` | Creation field border. |

#### Text

| Color | Theme name | Used for |
|---|---|---|
| `#FFFFFF` | Godot default `Label` and `RichTextLabel` color (the theme sets none) | Body text: `LabelText16`, `LabelText18` and other plain labels. |
| `#E7E6DA` | `RichTextLabelDialogueText18` | Dialogue and narration text. |
| `#EEF4F7` | `Button`, `OptionButton`, `MenuButton`, `LineEdit` font color | Control text. |
| `#FFFFFF` | `Button` hover, pressed and focus font colors | Control text while hovered, pressed or focused. |
| `#8C9DA6` | `Button`, `OptionButton`, `MenuButton` disabled font color | Disabled control text. |
| `#A1B4C0` | `LineEdit` placeholder color | Placeholder text in a field. |
| `#E2ECF1` | `ItemList` font color | List item text. |
| `#B0BDC3` | `LabelMuted`, `LabelMutedText14` | Secondary text. |
| `#D7B479` | `OpenGoldPalette/gold`, `LabelGoldText16`, `LabelGoldText19`, `LabelGoldText27`, `LabelText28Gold` | Headings and emphasized values. The party leader's name in party rows. |
| `#E7C477` | `LabelHighlightText24`, `PickerWorldHeading` | Language and New game dialog titles on the startup screen. World headings in the game picker. |
| `#79D6D4` | `OpenGoldPalette/party`, `LabelTealText18`, `AttributeBonus` | The party: its map arrow and combat markers. Map coordinates in exploration, the turn line in combat. Attribute bonuses in character creation. |
| `#FFFF55` | `OpenGoldPalette/hostile` | Name of a party member who will fight for the monsters. |

#### Controls

All buttons, option buttons and menu buttons share one set of states. Corner radius is 4 px.

| State | Background | Border | Theme name |
|---|---|---|---|
| Normal | `#293D48` | `#718C99`, 2 px | `normal` |
| Hover | `#365563` | `#B9DCE8`, 2 px | `hover` |
| Pressed | `#18313D` | `#E7C477`, 2 px | `pressed` |
| Disabled | `#1C2930` | `#42545F`, 1 px | `disabled` |
| Keyboard focus | none (drawn over the state) | `#F3D58B`, 2 px | `focus` |
| Selected (list row, `SelectedMemberRow`, `AttributeFocus`) | `#355363` | `#E7C477`, 2 px | `selected` |
| Field (`LineEdit`, `ItemList`, `PopupMenu`, `AttributeField`, scroll track) | `#14242C` | `#718C99`, 1 px | `field` |
| List row hover | `#2B424F` | `#8CADBD`, 1 px | `list_hover` |

`ItemList` guide lines are `#435965`. `LineEdit` read-only uses `disabled`. Scroll bar grabbers use `normal`, `hover` and `pressed`.

Level-up choices (`LevelUpChoice`) have their own states. Corner radius is 3 px.

| State | Background | Border |
|---|---|---|
| Normal | `#19262E` | `#506570`, 1 px |
| Hover | `#19262E` | `#B0C5CC`, 1 px |
| Pressed | `#304851` | `#506570`, 1 px |
| Disabled | `#141C21` | `#3C4A50`, 1 px |
| Keyboard focus | none | `#EBCB80`, 2 px |

#### Scores and hit points

| Color | Theme name | Used for |
|---|---|---|
| `#F3D55B` | `OpenGoldPalette/score_positive` | A positive score change. Hit points below maximum and above one fifth. |
| `#F08080` | `OpenGoldPalette/score_negative` | A negative score change. Hit points at or below one fifth of maximum, or at 0 or below. |
| `#E0E0E0` | `OpenGoldPalette/score_neutral` | A score change of 0. |
| `#80D99A` | `OpenGoldPalette/hp_full` | Hit points at maximum. |
| `#F3D55B` | `OpenGoldPalette/hp_low` | Exploration: hit points below one fifth of maximum. |
| `#F08080` | `OpenGoldPalette/hp_critical` | Exploration: hit points below one tenth of maximum. |
| `#10171C`, border `#687D88` | `ScoreNormal` | A score field that meets its requirement. |
| `#10171C`, border `#E6C28A` | `ScoreNormal` hover and pressed | The active score field. |
| `#651F27`, border `#687D88` | `ScoreUnmet`, `OpenGoldPalette/score_unmet_bg` | A score below the class requirement. |
| `#651F27`, border `#E6C28A` | `ScoreUnmet` hover and pressed | The active score below the class requirement. |
| `#E6C28A` | `OpenGoldPalette/score_active_border` | Active border on swatches and portraits. |

#### Shops

| Color | Theme name | Used for |
|---|---|---|
| `#C73838` | `OpenGoldPalette/shop_item_unusable` | An item the chosen member cannot use fully. |
| `#FFDB4C` | `OpenGoldPalette/shop_item_unaffordable` | An item the party cannot afford. |
| `#8C8C8C` | `OpenGoldPalette/shop_item_no_gain` | Armor or a shield that would not improve the member's Armor Class. |

#### Map

| Color | Theme name | Used for |
|---|---|---|
| `#000000` | `OpenGoldPalette/map_black` | Cells not yet seen. Backing behind the map and the solar map. |
| `#253038` | `OpenGoldPalette/map_seen` | Seen cells. |
| `#304747` | `OpenGoldPalette/map_visited` | Visited cells. |
| `#1B252B` | `OpenGoldPalette/map_grid` | Grid lines. |
| `#9CA8A7` | `OpenGoldPalette/map_wall` | Walls. |
| `#D7B479` | `OpenGoldPalette/gold` | Doors on the area map. The course and planet names on the solar map. |
| `#79D6D4` | `OpenGoldPalette/party` | The party arrow, on a `background` disc. |

#### Combat

| Color | Theme name | Used for |
|---|---|---|
| `#202D33` | `OpenGoldPalette/combat_board` | Battlefield backdrop. |
| `#253137`, `#29373C` | `OpenGoldPalette/terrain_even`, `terrain_odd` | Open ground, alternating cells. |
| `#64716D` | `OpenGoldPalette/terrain_obstacle` | Obstacles. |
| `#665238` | `OpenGoldPalette/terrain_difficult` | Difficult ground. |
| `#38662E` | `OpenGoldPalette/terrain_overgrown` | Overgrown ground. |
| `#172228` | `OpenGoldPalette/terrain_missing` | Cells off the map. |
| `#79D6D4` | `OpenGoldPalette/combat_party` | Number marker of a party figure without a sprite. |
| `#DD9874` | `OpenGoldPalette/combat_enemy` | Number marker of an enemy figure without a sprite. |
| `#E7C484` | `OpenGoldPalette/combat_selected` | The selected figure. |
| `#FFFFFF` | `OpenGoldPalette/combat_reachable` | Sprite tint of a conscious figure (no change). |
| `#A6A6A6` | `OpenGoldPalette/combat_unconscious` | Sprite tint of an unconscious figure. |
| `#1B282E`, `#344950` | `OpenGoldPalette/combat_row`, `combat_row_selected` | Party rows, normal and selected. |
| `#37191D` | `OpenGoldPalette/combat_hp_track` | The empty part of a party row's HP bar. |
| `#E2EDF0` | `OpenGoldPalette/combat_name` | Names in party rows. |
| `#A8C1C7` | `OpenGoldPalette/combat_detail` | Details in party rows. |

Battlefield overlays are drawn over cells:

| Color | Theme name |
|---|---|
| `#FFFFFF@0.18` | `combat_reachable_overlay` |
| `#66CCBF@0.23` | `combat_target_overlay` |
| `#66CCBF@0.60` | `combat_target_focus_overlay` |
| `#66CCBF@0.65` | `combat_effect_focus_overlay` |
| `#7380D9@0.25` | `combat_silence_overlay` |
| `#99BFFF@0.25` | `combat_circle_overlay` |
| `#8CD98C@0.30` | `combat_spirits_overlay` |
| `#D9F2FF@0.40` | `combat_wall_overlay` |
| `#409933@0.35` | `combat_overgrowth_overlay` |
| `#F2D966@0.70` | `combat_spiritual_overlay` |
| `#FF731A@0.80` | `combat_flame_overlay` |
| `#FFFAD9@0.75` | `combat_guardian_overlay` |
| `#D9E6FF@0.30` | `combat_moonbeam_overlay` |
| `#C7CCD1@0.35` | `combat_obscured_overlay` |
| `#8CCC59@0.38` | `combat_area_overlay` |

The palette also defines `combat_target` `#66CCBF`, `combat_silence` `#7380D9`, `combat_spiritual` `#F2D966`, `combat_flame` `#FF731A`, `combat_moonbeam` `#D9E6FF`, `combat_obscured` `#C7CCD1`, `combat_area` `#8CCC59`, `combat_quick_bg` `#3A2F12`, `combat_quick_border` `#D8B24A` and `combat_quick_text` `#F0CF6A`. No scene or script reads them by name.

#### Character creation swatches

The 16 `OpenGoldPalette/character_palette_0` to `_15` entries are the EGA palette, in order: `#000000`, `#0000AA`, `#00AA00`, `#00AAAA`, `#AA0000`, `#AA00AA`, `#AA5500`, `#AAAAAA`, `#555555`, `#5555FF`, `#55FF55`, `#55FFFF`, `#FF5555`, `#FF55FF`, `#FFFF55`, `#FFFFFF`. They are for appearance swatches only.

| Color | Theme name | Used for |
|---|---|---|
| `#667680` | `OpenGoldPalette/swatch_border` | Swatch border. |
| `#F1D29C` | `OpenGoldPalette/swatch_selected` | Selected swatch border. |
| `#FFFFFF` | `OpenGoldPalette/swatch_hover` | Hovered swatch border. |
| `#000000@0` | `OpenGoldPalette/swatch_focus_bg` | Focused swatch background (transparent). |
| `#253038`, border `#405058` | `OpenGoldPalette/swatch_disabled_bg`, `swatch_disabled_border` | Disabled swatch. |
| `#101820`, `#FFFFFF` | `OpenGoldPalette/swatch_dark_text`, `swatch_light_text` | Text on light and dark swatches. |

#### Other

| Color | Theme name | Used for |
|---|---|---|
| `#FFFFFF@0.80` | `OpenGoldPalette/drag_preview` | Tint of a dragged portrait. |
| `#FFFFFF` | `OpenGoldPalette/startup_fade_tint` | Startup fade. |

#### Colors set outside the theme

These do not follow the rule above. Leave them until the owner decides otherwise.

| Color | Where | Used for |
|---|---|---|
| `#FF5555` | `ship_combat.tscn`: `Maneuver`, `Range`, `SensorsOut` | Buck Rogers ship combat status text (EGA light red). |
| `#FFFF55` | `ship_combat.tscn`: `ShipName`, `Name` | Buck Rogers ship names (EGA yellow). |
| `#000000` | `rolf_tour_ending.cpp` | Ending screen backing. |
| Various | `spell_effects.gd` | Spell animation drawing. |

## Interaction and feedback

1. **Navigate.** Follow reading order with the keyboard. Keep focus visible, scroll it into view and restore it on return. A hover highlight follows the pointer. A persistent selection stays on the chosen object when focus moves to its command.
2. **Act.** Give each visible command a predictable target. Use the same outcome for mouse and keyboard. Show shortcuts only in modes where they work. Provide an alternative to dragging. Prevent movement keys from leaking into the map while editing or choosing a target.
3. **Respond.** Show the pressed state on activation. Update the affected value and dependent information in place. Preserve scroll position, selection and input when recovery is possible. If a command is unavailable, explain the blocking condition near it.
4. **Recover.** Distinguish leaving a page, canceling a pending choice and undoing a completed action. Check the handler before promising any of them. The [Original combat view tests](../tests/original_combat_view_tests.gd) cover both Escape and **Undo move** in a specific restored movement state. That behavior is state-dependent.

## Review at playing size

Use the [project review procedure](UI-DESIGN.md#opengoldbox-review). Compare the same save or fixture, ruleset, selection and content before and after. Record the player task, observed problem, proposed change and what would count as a regression.

- **Fit.** Inspect 1920 × 1080, 1600 × 1000 and 1120 × 800. Check 100% and 200% text and the intermediate 25-point steps where wrapping changes. Test English, Spanish and French. Distinguish supplied game text from interface strings when checking translation.
- **Extremes.** Start with the densest legal state and widest values. Check long names, empty and full lists, and sparse states separately. Reflow groups first, then scroll the region that grows. Protect the active choice and exit.
- **Transitions.** Repeat a command, switch selection, hit a limit, cancel and return. Check pointer and keyboard paths separately. Watch for moving targets, hidden focus and stale details.
- **Comprehension.** Ask a reviewer to identify the actor, target, cost and expected result from the screen alone. Record any plausible wrong reading. If the explanation supplies a fact missing from the screen, revise the screen.

A static illustration can establish proximity and hierarchy. Verify input, scrolling, text scaling and actual rules outcomes in a running build before accepting an implementation.
