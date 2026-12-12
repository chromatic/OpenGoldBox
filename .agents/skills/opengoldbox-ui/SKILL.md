---
name: opengoldbox-ui
description: Design, critique, implement, or visually verify OpenGoldBox Godot interfaces. Use for screen mockups, dialogs, menus, selectable rows, themes, responsive layout, keyboard navigation, localization fit, and UI regressions in the game, demos, or Godot developer tools.
---

# OpenGoldBox UI

**Gameplay correctness → Decision support → Readability → Visual quality.**
Reject a gain that compromises a higher priority. An unreadable fact cannot support a decision.

Work from the active checkout. Follow [contributor guidance](../../../AGENTS.md), the screen requirements, approved decisions, session board and applicable [SRD workflow](../../../docs/PROJECT-REFERENCE.md#docs-srd-workflow). Keep private materials local and use approved art.

## Respect the requested stage

- **Question or audit** — Answer or report findings only. Separate visible evidence, assumptions and recommendations.
- **Design for review** — Give a written proposal and labeled static sketch with realistic content, reflow notes and interaction details. For the game, show 1920 × 1080 and describe the compact view. Stop for comments. No scripts, prototypes, launchers or project edits.
- **Construction or repair** — Require explicit implementation authorization. Review new designs first. Restore specified behavior from its approved reference. Read [Godot construction and verification](references/godot.md) before editing or testing.

Reuse decisions within their approved scope. Before choosing unresolved layout or control behavior, ask visible questions numbered from 1 each round. Give a recommendation and tradeoff, retain stable decision ledger IDs and wait for answers.

## Before choosing a layout

Use the [screen worksheet](../../../docs/UI-DESIGN.md#screen-worksheet) for the player’s or tool operator’s task. Report the decisive evidence concisely.

1. **Understand the mechanics.** Start with the existing screen, campaign, ruleset, actor and state. Enumerate legal actions, including shortcuts, implicit actions and cancellation. Trace their targets, costs, results and return path. Verify every gameplay claim, including sample numbers and relationships implied by grouping, against the rules source and current handlers. For [Original rules](../../../docs/CAMPAIGN-GUIDE.md#docs-original-rules), compare the title’s source under `~/GoldBox/original_src` with OpenGoldBox and check approved differences. Flag unresolved discrepancies. Omit unverified effects from mockups.

2. **Establish cause.** Trace each claimed effect to its inputs. Hold other inputs fixed and vary the supposed cause. Separate independent rolls, modifiers, totals and thresholds. Identify what stays unchanged. Label hypothetical comparisons. Only call rolls consecutive when the session history confirms it.

   In Pool of Radiance under Original rules, a dwarf’s Strength rising from 15 to 16 leaves the Fighter limit at 7. Reaching 17 raises it to 8. Starting gold uses a separate class-based roll.

3. **Justify each component.** Identify the decision, the facts needed together and how the component helps the player act or verify the result. For a bonus, connect the source, signed contribution and affected value in one readable group. A skill list alone leaves the contribution unexplained. Remove additions that only fill space.

4. **Design for the most demanding valid states first.** Trace which choices and thresholds change the information or controls a player needs. Identify the most facts needed together, the widest values and the longest labels. Verify which combinations can actually occur. Check separate cases when the extremes cannot coexist.

   In Pool of Radiance under Original rules, a human thief with Dexterity 18 gets bonuses to five thief skills. At 16 only Open Locks gets a bonus. At 15 none do. Plan for all five, then check the simpler rolls. A dwarf’s starting Dexterity is capped at 17.

## Challenge the proposal

Compare dense, typical and sparse states, including empty states where possible. Walk transitions such as rerolls. Can the player compare values in place and repeat an action without chasing a moving button? Keep labels, columns, actions and focus stable when their purpose stays the same. Check that simpler states still look balanced, without empty panels or oversized content.

Look for a plausible wrong reading. Try a case where the input changes but the result stays fixed. Compare against a matched baseline for lost information, misleading emphasis, clutter, clipping and extra work. Trace mouse and keyboard separately through focus, scrolling, selection, confirmation, cancellation and return. Apply the [display and interaction checks](../../../docs/UI-DESIGN.md#opengoldbox-review), including long translations and 200% text at 1120 × 800.

**Verify the outcome.** Hide the explanation. Read the actual screen or sketch at playing size. State the answer the player needs and point to the visible evidence for each part. Can they tell what changed, why, and what the next action does? If the answer depends on the designer’s explanation, revise or withhold the proposal. For implementation, verify fit with matched renders and behavior with direct input. Report which states were checked and any remaining gaps.

## Judge the composition

Check the focal point, grouping and path to the next action. Preserve the game’s visual language. Give comparable facts consistent type size, weight, alignment and spacing across groups. Reserve emphasis for what matters most to the decision. A longer calculation may need more room without deserving a larger font.

- **Summary** — Align scores in a readable column. Dim button shapes make read-only values look disabled.
- **Wizard** — Emphasize the current choice. Keep Back and Next predictable and reset away from routine navigation.
- **List and details** — Keep the selection visible and identify the item beside its effect and price.

Make controls recognizable at rest with boundaries, contrast and padding. Distinguish focus from selection without relying on color. Explain unavailable actions without requiring hover.

[Compare with keeping the current screen](../../../docs/UI-DESIGN.md#evaluate-a-change). Name what works, the most consequential failure, the smallest useful correction and a concrete test. Keep the current design when no gain is evident.
