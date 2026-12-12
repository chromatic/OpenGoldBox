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
| [Original Attributes](../tests/original_creation_view_tests.gd) · English · keep or reroll | All six scores and **Roll again** are available together. | Disabled-looking names and staggered values occupy a thin left strip. A large empty panel begins behind the content. Align the scores and use adjacent space for verified effects. |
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
- **Shared budget.** Put the attribute total and points left immediately to the left of **Roll again**. Distinguish points available to spend from points still required to deduct. Update the score, budget and affected results together.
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

Check contrast over the actual background, including the busiest artwork. Use a solid backing where text loses definition. Pair color with a sign, label, icon or shape. Reserve muted text for secondary information. A disabled action can be muted while its explanation stays readable.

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
