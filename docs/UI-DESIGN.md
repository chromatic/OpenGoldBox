# UI design for PC software and games

[Documentation index](../README.md#documentation) · [UI style guide](UI-STYLE-GUIDE.md) · [Screen worksheet](#screen-worksheet) · [Color scheme](#color-scheme-and-consistency) · [Examples](#lessons-from-existing-interfaces) · [Evaluation](#evaluate-a-change) · [OpenGoldBox](#opengoldbox-review)

**Design standard for review.** Start with what people do. List the actions on each screen, then the information people need to choose and carry out each action. Only then consider the layout. A review can conclude that the existing screen works well.

This guide is usable on its own. Contributors using Codex can invoke the [repository skill](../.agents/skills/opengoldbox-ui/SKILL.md) with `$opengoldbox-ui`. If another copy has the same name, specify the repository path. [Codex skill discovery](https://developers.openai.com/codex/skills/) explains the search locations. Follow the [project review boundaries](../AGENTS.md#scope-and-review-boundaries) for design and implementation.

## What good means for PC software

A useful interface lets someone understand the situation, make an informed choice, carry it out accurately and recognize the result. Test a first visit and a repeated task. Experienced users often know exactly what they want to do but still need current values, warnings and feedback.

| Goal | What to look for |
|---|---|
| Completeness and discoverability | Every supported task has a reachable path. A new user can distinguish commands, editable values, selections and read-only text. |
| Decision support | The user can see which object will change, compare relevant values in consistent units and understand consequences before committing. |
| Useful information density | Related facts fit together at a readable size. Space separates groups, keeps controls stable or accommodates changing content. Repetition earns its place by preventing a mistake or a trip to another screen. |
| Clarity and visual quality | Headings, alignment, spacing, typography and contrast make the most important change easy to spot. Keep labels with values and line up comparable numbers. |
| Efficiency | A frequent task has a short, repeatable path. Check keystrokes, pointer travel, scrolling, forced switches between devices and repeated data entry. |
| Consistency and predictability | The same command behaves consistently. When a mode changes what a key or click does, the new meaning is apparent before use. |
| Feedback and recovery | Distinguish focus, selection, preview, progress and completion. Explain failures and retain valid input. Make cancel safe, offer undo when possible and protect costly commitments. |
| Accessibility | Text scales without losing essential content. Keyboard focus stays visible and follows reading order. Pointer targets remain distinct. Color and hover have alternatives. |

These goals draw on [Nielsen Norman Group's usability heuristics](https://media.nngroup.com/media/articles/attachments/Heuristic_Summary_Letter_compressed.pdf) and [Microsoft's desktop layout guidance](https://learn.microsoft.com/en-us/windows/win32/uxguide/vis-layout). Use the goals to identify tradeoffs. For example, a confirmation costs an extra action but can prevent losing an afternoon's work.

## What PC games add

- **Mechanical fidelity.** Establish what the current game and rules permit the player to know. Show known costs, valid targets and applicable restrictions. Preserve fog of war, unidentified items and uncertain outcomes where intended. Distinguish an estimate from a guarantee.
- **Flow.** Give attention to the decision currently in play. A player moving through town needs a stable view and quick input. When a scripted choice pauses movement, the passage and responses become central. Preserve orientation and the route back.
- **Mastery.** Make unfamiliar actions discoverable while keeping common sequences efficient. A player should be able to repeat a legal keyboard action without returning to the mouse to dismiss routine feedback.
- **Immersion and visual identity.** Use the game's art, scale and vocabulary consistently. An image can communicate identity, location, threat or atmosphere. Estimate how many assets the design needs across the whole campaign and how the screen works when an image is absent.

Check whether a player can understand the current interaction and still read it at their chosen settings. See [UI context](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/114) and [text display](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/101) in Microsoft's game accessibility guidance.

## Screen worksheet

For a whole-product review, first index the screens by entry point, purpose, states, exits and evidence. Mark each state as observed, inspected in source or unverified. Split states whenever the decision, available actions or meaning of an input changes. A single scene can contain exploration, a passage, a choice, a shop and a treasure pile.

### 1. Enumerate actions

Record the screen, state, task, user, rules or permissions, entry point and expected outcome. Walk the task from the previous screen through its result. Include actions on the scene itself, shortcuts, implicit actions, selections, mode changes, alternate paths, cancel, recovery and return. Record an unavailable action when the user has reason to expect it.

Copy one row per action. Give related actions stable IDs so the information list below can refer back to them.

| ID and state | Action and purpose | Keyboard path | Pointer path | Preconditions and unavailable reason | Commit, result, cancel and return |
|---|---|---|---|---|---|
| E1 · Town | Step through an ordinary doorway | Up | Step button | Movement available, passage traversable | A step advances time and may trigger an event. Turning back is another action. |
| E2 · Passage | Read the event and advance | Enter | Continue | Passage waiting for acknowledgement | The script advances. No previous-page command is assumed. |
| E3 · Response list | Select an offered reply | Move focus in the list with arrow keys | Select a row | More than one response offered | The highlight can change before commitment. |
| E4 · Response list | Submit the selected reply | Enter | Choose | A response is selected | The script receives the choice. Record the resulting state and any actual exit option. |

These rows illustrate one part of the [exploration flow](CAMPAIGN-GUIDE.md#docs-keyboard-exploration). Check each route against the actual event. A locked door, a typed answer or a timed transition needs different rows.

### 2. Map information to decisions

For each action ask what could cause someone to choose differently, hesitate or make a mistake. Include information they must **monitor** even when they take no action. Identify the source of each fact and when it changes.

| Action | Decision | Facts needed together before acting | Feedback to inspect afterward |
|---|---|---|---|
| E1 | Proceed or investigate first | Visible path, facing, active Search mode, known time cost and any obstruction | New position, blocked path or event |
| E2 | Ready to continue | Readable passage, any remaining text and the active Continue command | Next passage, prompt or return to movement |
| E3–E4 | Which response to give | Relevant question, offered replies, current selection and any cost the rules disclose | Chosen response acknowledged, state change or refusal |

### 3. Set priorities and relationships

Record how often the action occurs, the cost of a mistake and the urgency of the information. Label estimates as such. A rare warning about permanent loss can outrank a common command.

| When the user needs it | Treatment to consider |
|---|---|
| Continuously monitored or needed across several actions | Keep visible and in a stable place. |
| Needed for the current choice | Show beside the action or subject while relevant. Keep alternatives and their consequences visible together. |
| Occasionally needed to explain or inspect | Offer details through keyboard focus and pointer access, or a separate view that preserves the selection. |
| Already clear, unrelated or intentionally unknown | Omit unless repeating it prevents a specific error. Never expose hidden state to fill space. |

Cross-check both ways. Every action should have the information it needs. Every visible element should support a decision, orientation, monitoring, learning or atmosphere. Identify competing demands before moving anything. For instance, replacing exact HP with a bar helps a quick scan but a healing decision may require the exact deficit.

## Color scheme and consistency

**Keep the same color for the same job across screens.** Players learn what they can click, where focus is and which choice is active. Moving to the next step should preserve those cues.

Use the [shared Godot theme](../src/OpenGoldBox/godot/themes/opengold.tres) and the [style guide’s visual standards](UI-STYLE-GUIDE.md#visual-standards). Reuse the control style and its states together. Even an existing theme color can mislead when used for a different purpose. For example, filling a read-only heading with the normal button face makes it look clickable.

| Compare | What should stay consistent |
|---|---|
| Backgrounds and panels | Use the same base surface, panel contrast and separators as adjacent screens. Keep large areas neutral so a small accent still stands out. |
| Text and emphasis | Match the heading, body and secondary text styles used for equivalent information. Reserve gold for the established hierarchy. |
| Controls | Preserve the normal, hover, pressed, disabled and keyboard focus treatments. A selection must remain identifiable when focus moves away. |
| Game feedback | Use the established colors for gains, losses and warnings. Pair them with a sign, label or symbol so the meaning survives without color. |

**Review the transition.** Capture the previous, changed and following screens at the same size, text scale and theme. Compare them side by side, then move through them in the game. In character creation, compare Alignment, Attributes and Combat appearance. Check whether the background changes brightness, a new accent dominates the screen or **Back** and **Next** appear to change state without a reason. Check text contrast on the actual surfaces.

Treat an unexplained difference as a regression. If a new distinction is necessary, document what the player needs to recognize and define it in the shared theme for every equivalent use.

## Lessons from existing interfaces

**Civilization V** is a useful example of density. To decide whether to move a citizen from one tile to another, the player can examine worked tiles, population growth and current production on the [city screen](https://downloads.2kgames.com/civ5/site13/community/feature_manual/Civ_V_Manual_English_v1.0.pdf#page=67). Showing these together lets the player weigh growth against completing a project. Splitting them across tidy tabs would force the player to remember one value while inspecting another. A comparable OpenGoldBox decision is whether a particular party member should buy an item given current equipment, carrying capacity and the shared purse.

The examples below suggest checks to run. They do not establish that a particular layout will improve another product.

| Reference and observed technique | Transferable question |
|---|---|
| [Excel](https://support.microsoft.com/en-us/excel/get-started/freeze-panes-to-lock-rows-and-columns) keeps chosen headings visible during scrolling. [VS Code](https://code.visualstudio.com/docs/editing/editingevolved#_peek) embeds a definition in context. | Can someone inspect details without losing the row, subject or location they were working on? |
| [Europa Universalis IV](https://forumcontent.paradoxplaza.com/public/79250/EuropaUniversalisIV_Manual.pdf#page=60) provides a ledger for comparisons across nations. | Which comparisons justify a dedicated view, and which belong beside the immediate decision? |
| [Factorio](https://wiki.factorio.com/Production_statistics) filters production and consumption over different periods. [RimWorld](https://rimworldwiki.com/wiki/Work) lets players assign priorities by colonist and job. | Can the user identify what a number measures, who it belongs to and which settings affect it? |
| [Pool of Radiance](https://mocagh.org/ssi/addlecollectors-alt-manual.pdf#page=6) changes encounter commands with distance. [Baldur's Gate](https://mocagh.org/bioware/baldur-manual.pdf#page=9) and [Icewind Dale](https://www.mogelpower.de/manuals/Icwind_Dale_Manual_Englisch.pdf) provide several dialogue-window sizes. | When the task switches from moving to reading, which commands remain useful and how much text fits? |
| A [Pathfinder player discussion](https://steamcommunity.com/app/1184370/discussions/0/3044985412488398174/) illustrates confusion about which companion makes a dialogue check. [Baldur's Gate 3](https://forums.larian.com/ubbthreads.php?Number=792863&ubb=showflat) added dialogue font size and background options. | Can players tell who acts and read the consequences beside the choice? Does the game allow this information to be known? |
| [XCOM 2](https://www.feralinteractive.com/en/manuals/xcom2/latest/linux/) shows movement ranges by action cost. [Jagged Alliance 2](https://cdn.akamai.steamstatic.com/steam/apps/545210/manuals/JA2_Manual_English.pdf?t=1502453641#page=35) shows costs at the cursor. | Can players see the cost of a destination before committing by pointer or keyboard? |

## Evaluate a change

State the problem and the smallest **useful outcome** before drawing a proposal. Identify what must stay intact. Try one change at a time where practical. Compare against keeping the current screen.

| Measure | Record for the current screen and the candidate |
|---|---|
| Task success and safety | Correct subject, intended action, resulting state, errors, unintended commitments and recovery. |
| Information available | Which required facts are simultaneously readable, which require navigation or recall, which are duplicated and which are missing. |
| Effort | Count keys and clicks separately for equivalent routes. Note device switches, pointer travel, dialogs, scrolling and time to completion where measured. |
| Readability and orientation | Lost digits, clipped or overlapping text, visible choices, legible focus and selection, contrast, preserved artwork and context on return. |
| Coverage and cost | Affected modes, languages, window sizes, shared controls, new artwork, translations, implementation and maintenance. |

Record the baseline, proposed target, observed result, tradeoffs and evidence gaps. Keep predictions distinct from measurements. A reduction in clicks cannot compensate for an incorrect recipient or an unreadable price. Choose **keep**, **revise**, **defer** or **recommend for approval** and explain why. Approval of a sketch alone does not authorize code.

For example, in a desktop editor, try switching records with unsaved changes. Trace Save, Discard and Cancel from both input devices. Check that Cancel restores the draft, selection and focus. Try a failed save. A faster record switch that silently discards edits fails the task.

## OpenGoldBox review

1. **Identify the ruleset and the task.** Check the relevant campaign, [Original rules](CAMPAIGN-GUIDE.md#docs-original-rules), [training services](RECOVERY-GUIDE.md#docs-training-hall) and actual handlers. A New Phlan SRD skill lesson, Original class advancement and Buck Rogers career advancement are different decisions. Keep leader, selected character, acting character and transaction recipient distinct.
2. **Compare equivalent states.** Record revision, save or fixture, rules, party, art, event, selection, client size, language, text scaling and input path. Match these across versions. A test scene may use a different surrounding layout. A generated concept can convey appearance but cannot prove text fit or input behavior.
3. **Stress the layout.** Follow the [display baseline](PROJECT-REFERENCE.md#docs-tech-display-baseline) and [localization guidance](PROJECT-REFERENCE.md#docs-localization). Inspect 1920 × 1080, 1600 × 1000 and 1120 × 800, including 200% text at the smallest size. Check English, Spanish and French, intermediate wrap points, empty and full lists, long names and the largest relevant party. For a developer tool use its own supported sizes and data.
4. **Check the interaction.** Trace entry focus, selection, commitment, cancellation and return with each supported device. Verify enabled, disabled, hovered, pressed, selected and keyboard focus states. Inspect actual renders. A test that emits a button signal can bypass an unreachable control. See [Godot checks](../.agents/skills/opengoldbox-ui/references/godot.md) and the [theme guide](PROJECT-REFERENCE.md#docs-ui_godot_themes).
5. **Compare colors across screens.** Follow the [color consistency review](#color-scheme-and-consistency) and record any intentional differences.

### Worked evaluation · Slums encounter

At revision `a91410742`, the [campaign screen audit](../tests/ui_audit.gd) used a six-member SRD test save at (0, 1) in the Slums. One step south triggered a short hobgoblin passage. At 1120 × 800 with Spanish controls the same English passage fit at 100% text. At 200% only its opening three words were visible before scrolling. Removing the repeated district heading in a concept still left the first sentence incomplete. The concept also differed in resolution from the capture.

**Verdict — revise.** Counting a reclaimed line overstated the benefit. A more useful proposed test for this particular passage is whether the whole message and Continue fit together at 200% without reducing type. Then check the next list of responses, a named speaker, a concealed map and the ordinary walking view. Long narratives can still require scrolling. The proposed improvement remains unverified.
