# The legal command list: where its time goes

Status: proposal, 2026-12-08. Nothing here is implemented. Numbers come from a callgrind profile of the expedition route (170.4 G instructions) taken on `pr/vitals-text` at `c5d6bda3`. The route is at 149.8 G after later changes, so each share below is a little larger today.

## Why look at it?

Building the legal command list costs 32 G instructions. That's 18.8% of the profiled route, or about 21% of the route as it stands now. Nothing else is as large. Building the snapshot costs 26.6%, but most of that is this list, because the snapshot reads it.

The list is built once for each state: 57,299 builds for 56,604 commands. Each build averages about 517 thousand instructions.

## What is the list for?

It holds what the active creature may do right now. Three things read it:

- The player's menu and the computer player pick a command from it.
- `submit` checks that a command is in it. `same_command` compares the revision stamp, actor, target, verb, destination, and item, so a command from an older state is rejected.
- `build_snapshot` reads it to fill each combatant's weapon facts.

That last point matters for any change. A command carries the revision of the state it was built for, so a command reused in a later state has to be stamped again. The list can't simply be kept.

## Where does the time go?

Shares are of the profiled route. Calls are from callgrind.

| Part | Share | Calls |
| --- | --- | --- |
| `movement_reach`, the squares a creature can move to | 4.9% | 50,686 |
| `offer_spells` | 3.1% | |
| Aiming an area spell: `room_for` for each board square | 2.2% | 3.8 M |
| The antimagic filter: `find_spell` on every command | 1.6% | 2.3 M lookups |
| `shield_blocks_bow` | 1.35% | 28,107 |
| The `add` lambda, which builds each command's strings | 0.9% | |
| `expected_damage` in the pass after the list is built | 0.7% | 176,380 |
| `find_actor` in the ordering pass | 0.3% | 10.2 M |

These add up to about 15%. The rest is spread over the many smaller offers (features, items, reactions).

## What did an earlier description get wrong?

It said the list is rebuilt for the whole fight when one creature acts. It isn't. The list is already for the active creature only. The waste is finer than that: each command changes the state a little. The build then starts again from nothing.

## What are the options?

**A. Local fixes that leave the list exactly as it is.** Each one is small and checked on its own.

1. The antimagic filter works out `magic` for every command (a `find_spell` lookup each) before it tests the conditions that are almost always false: the field's `no_magic_`, the actor standing in an antimagic square, the actor befuddled, the target standing in one. Testing those first avoids the lookups. The target's square is tested only for a command that has a target. The predicate has no side effects, so the result is the same. The ceiling is the 1.6%.
2. While an area spell is aimed, the list offers every board square the spell can reach. `room_for` was asked about each one, but only Dimension Door uses the answer. Asking it only for Dimension Door gives the same list. The ceiling is the 2.2%.
3. `movement_reach` already remembers its last answer by comparing the whole grid and budget. A hit still pays to build the grid it compares. A key made of counters for what the grid reads (the actor's position and movement left, the occupants, the terrain, the zones) would skip that. The ceiling is the 4.9%.

Two local fixes were tried and dropped. A memo for `shield_blocks_bow` paid 0.03%. Skipping the banished-creature pass when nobody is banished paid 0.2%. The lesson is that a repeat inside one build is rarely the cost. The first call is.

**B. Cache the list in sections, each with the counters it reads.** The list would be the moves, the attacks, the spells, and the features, joined in today's order. A section is rebuilt only when a counter it declares has moved. The order has to stay what it is now, because the computer player takes `offered.front()` in places and 41 verbs depend on where they sit. The cost is a counter for every input a section reads. A missed input is a stale list. This is the "per-actor revision counters" idea. It is the largest change here, and its ceiling is most of the 15%.

**C. Build the list on demand, one verb at a time.** Not recommended. `submit` needs the whole list to validate a command, the menu shows it all, and the computer player scans it. Every reader would end up asking for everything.

## What is the recommendation?

Do A1, A2, and A3, in that order, and measure after each. They total at most about 9%. They need no new concept. Then look at the sections again. Do B only if what is left of the list still costs more than 10% of the route, because B is the one that can go wrong in a way the fixtures might not show.

## How would we know a change is safe?

- The 147 expedition fixtures stay byte-identical (`tools/measure_route.sh --compare`).
- `OPENGOLD_VERIFY_CACHES` already rebuilds the kept list on every hit and aborts on a difference. Any new cache gets the same `require_fresh` check. The verified route has to pass.
- For A3 and B, a test mutates each declared input in turn (move the actor, spend its movement, open a zone, put a creature in a square) and checks that the cached answer equals a fresh build.
- A reused section is stamped with the current revision before it is handed out. A test checks that a command from the previous state is still rejected.

## What isn't known yet?

- Whether the area-aiming cost is spread across many fights or comes from a few. A3 and B are worth less if it's a few.
- How the cost divides inside `offered_commands`. The profile gives inclusive costs for its callees, but the body is about 2,000 lines. Its sections aren't separated in the data.
- How many of the 3.8 M `room_for` calls repeat a square within one build.
