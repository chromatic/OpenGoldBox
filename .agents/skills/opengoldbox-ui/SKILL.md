---
name: opengoldbox-ui
description: Design, critique, implement, or visually verify OpenGoldBox Godot interfaces. Use for screen mockups, dialogs, menus, selectable rows, themes, responsive layout, keyboard navigation, localization fit, and UI regressions in the game, demos, or Godot developer tools.
---

# OpenGoldBox UI

Work from the active OpenGoldBox checkout. Read the applicable [contributor guidance](../../../AGENTS.md), the relevant screen requirements and approved decisions. Use the project's session board for changes. Follow the current [SRD workflow](../../../docs/PROJECT-REFERENCE.md#docs-srd-workflow) for SRD work. Recheck paths and defaults against the checkout when docs and scenes differ. For a screenshot alone, distinguish visible findings from assumptions about behavior.

For design and critique, use the [UI design guide](../../../docs/UI-DESIGN.md) and its [screen worksheet](../../../docs/UI-DESIGN.md#screen-worksheet). Treat proposed examples as review material. Existing requirements and explicit decisions take precedence.

## Respect the requested stage

- **Question or audit** — Answer or report findings. Prioritize anything that blocks the player's task, hides a choice, or causes an unintended action. Give the screen and state, evidence, player impact, and smallest useful correction. Keep recommendations separate from edits.
- **Design for review** — Provide a written proposal and static sketch. Stop for comments. No code, runnable prototype, scripts, launcher, or project edits. Approval of a design by itself does not authorize implementation.
- **Construction or repair** — Proceed within explicit implementation authorization. Preserve approved layout and behavior. For a new design, get the static proposal reviewed before building. A repair restoring a specified behavior can use the existing reference directly. Read [Godot construction and verification](references/godot.md) before editing or testing.

Before making independent layout or control decisions, check existing approvals for that exact context. Ask only about unresolved choices. Follow applicable project and user instructions for questions. Write questions visibly in chat, numbered from 1 each round. Give a recommendation with the player-facing tradeoff. Keep stable topic IDs in the decision ledger across rounds. Wait for the relevant answer before committing to a choice.

## Design around a player task

1. For each screen and state in scope, list the actions first, including shortcuts, implicit actions, cancellation and return. For each decision identify what the player must know before acting and what feedback shows the result. Trace the actual flow through a neighboring screen. Identify the game and ruleset, check its mechanics, and flag discrepancies between documented and observed behavior. For a developer tool, follow the operator's task.
2. Give the screen one clear reading order. Align related labels and values, keep units with values, place consequences near the action, and group secondary actions by purpose. Preserve the game's visual language using the closest existing heading, body, panel and spacing variations. Check the hierarchy with real game text and the busiest plausible party or list.
3. Make buttons and selectable rows recognizable at rest through shape, boundaries, padding and contrast. Specify normal, hover, pressed, selected, disabled and keyboard focus states where relevant. Make focus distinguishable from selection even when both apply. Pair color cues with text, shape or an icon. Explain unavailable actions where the player can find the reason without hovering.
4. Trace mouse and keyboard routes independently. Cover entry focus, traversal in both directions, scrolling to the focused row, activation, cancellation, and focus after closing. Distinguish highlighting a row from confirming it. Check that a modal consumes input before the screen behind it.
5. Show what stays visible, wraps, reflows or scrolls when space runs out. For the game, sketch the 1920 × 1080 reference view and describe the 1120 × 800 case with 200% text and long translations. Use the tool's own constraints for a developer tool.

Walk the flow locally. Keep private project materials local unless authorized to share them. Use approved art and the project's current image rules. A text wireframe works for structural review. Label generated concepts and keep exact labels and behavior in the written spec. Use matched game captures to judge text fit, dimensions and input behavior, with direct input checks for interaction. Generated concepts cannot establish those results.

## Practice visual judgment before proposing a layout

At a glance, identify the focal point, the groups and the path to the next action. Then read at the player's actual scale. If the eye goes first to an empty panel, a divider cuts through text or the player must hunt for related values, explain which decision suffers. Space earns its place when it separates groups or keeps changing content stable.

Choose a familiar pattern for the task. These examples illustrate the principle without prescribing a layout.

| Pattern | Poor example | Good example and why |
|---|---|---|
| Read-only summary | On Original Pool's Attributes screen, each score starts where its label ends. Dim button shapes suggest unavailable actions. | Align all six scores in one column beside legible labels. Keep the character's class, HP, age and gold with the roll. Players can scan straight down and judge the whole result before rerolling. |
| Wizard navigation | A seven-step progress list dominates the page. Start over competes with Next. | Give the current step visual priority. Keep Back and Next predictable, make the effect of Next clear and separate reset from routine navigation. This reduces the risk of losing a draft. |
| List and details | A selected item and its description are separated by a large empty region. The description gives no item name. | Keep the selected row visible and repeat its name beside the effect and cost. The player can verify which item a purchase would affect. |

For a short critique, name one feature to preserve, the most consequential failure and a concrete check for success. If the player can already make the decision comfortably, leave the layout alone.

## Review deliverable

Keep the proposal as small as the change permits. Include a labeled static sketch with realistic content, a compact view or reflow notes, and the interaction details that a picture cannot show. Distinguish existing behavior, proposed changes and open decisions. For ambiguous controls a useful table is:

| Control | Visible state and reason | Mouse and keyboard action | Result and next focus |
|---|---|---|---|
| Existing or proposed label | Include disabled and selected cases | Separate navigation from confirmation | Include cancel or failure if relevant |

Compare with the current screen using the [evaluation criteria](../../../docs/UI-DESIGN.md#evaluate-a-change). Name the acceptance checks that would demonstrate the approved result. Recommend keeping the current screen if no useful gain is evident. For implemented work, report actual checks, screenshots inspected, omissions and remaining risks.
