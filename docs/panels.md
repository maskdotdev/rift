# Update a card without rebuilding the game

Use a panel when a game already knows how to render the content of a card
and needs to change its layout, or add a local detail view. The host defines
the fields, labels, links, Boolean facts and the area the card can use.
TypeScript selects the rows, conditions and destinations. The game receives
at most 176 bytes of data and needs no JavaScript runtime.

For example, a stock card can put two fields side by side when space is
short. A later update can add a page listing other uses for the item. The
update can only use fields and links the installed host understands. A new
gesture, a new source of information or an action that changes game state
still needs host support.

## Define the contract once

Keep roles in stable order. Each name in a list maps to its zero-based
index. The host supplies the same IDs and names each semantic control by
purpose. A field and a link have separate ID spaces.

```ts
import {compilePanel} from "../tools/panel.ts";

const roles = {
  fields: ["primary", "secondary", "detail"],
  links: ["more", "back"],
  facts: ["wide", "details"],
  required: ["primary"],
} as const;

const bytes = compilePanel(roles, {
  rowGap: 6, columnGap: 8,
  pages: [
    [
      [{field: "primary", share: 2}, {field: "secondary", when: ["wide"]}],
      [{field: "secondary", unless: ["wide"]}],
      [{link: "more", to: 1, when: ["details"]}],
    ],
    [
      [{field: "detail", when: ["details"]}],
      [{link: "back", to: 0, when: ["details"]}],
    ],
  ],
});
```

The helper ships in `share/Rift/tools/panel.ts` in the installed SDK.
Use an existing build tool to write the returned `Uint8Array`. The host
owns delivery, signature verification, compatibility and rollback. Bind
the package to the correct role contract and version before loading it.

## Load and lay out

```cpp
#include <rift/panel.hpp>

constexpr rift::panel::Contract roles{
    .fields = 3, .links = 2, .facts = 2, .required = 1u << 0};

bool admit(rift::panel::Program& active, std::span<const std::uint8_t> bytes) {
    rift::panel::Program candidate;
    if (!candidate.load(bytes, roles)) return false;
    // Check any extra game rules here. For example, never offer detail
    // where the game has no detail data to show.
    for (std::uint8_t facts = 0; facts != 4; ++facts) {
        if (!(facts & 2) && candidate.follow(0, facts, 0)) return false;
    }
    active = candidate;
    return true;
}

auto arrange_card(const rift::panel::Program& active, rift::Rect bounds,
                  std::uint8_t page, bool wide, bool has_details) {
    const auto facts = std::uint8_t((wide ? 1 : 0) | (has_details ? 2 : 0));
    return active.layout(bounds, page, facts, [](rift::panel::Item item, float width) {
        if (width < 60) return 0.f;
        return item.link() ? 44.f : item.id == 1 ? 30.f : 24.f;
    });
}
```

Load into a candidate and preflight supported languages and sizes before
activation. A failed load keeps the prior program. A successful load owns
its records and can release the input buffer. Keep the host’s close action
and any privileged actions outside the panel.

* Measure without painting. Return the required height for each width,
  including space for translated text. Return zero if the content cannot
  fit. A row takes the height of its tallest visible cell. A wholly hidden
  row takes no space. Link targets must be at least 44 by 44 logical units.
* Only paint the returned placements when the whole layout fits. Otherwise
  draw a complete fallback card or reject the frame. Use the regular
  `rift::compose` transaction and register controls only for visible links.
* Route taps, keys and gamepad through the same published controls. After
  activation call `active.follow(page, facts, link_id)` and change the page
  only if it returns a destination. Page zero is a valid destination.
  `follow` resolves a route. It does not check whether a control is covered,
  enabled, or present in the last published frame.
* Keep the page in host state. On a fact change, `fields(page, facts) == 0`
  means the page is unavailable. Cancel pending input and return to the
  first page. Cancel input and reset the page on program replacement as well.

## RPNL version 1

All quantities below are unsigned bytes. The length must be exactly eight
header bytes plus one to 24 seven-byte cells. There is no trailing data.

| Bytes | Meaning |
| --- | --- |
| 0–3 | ASCII `RPNL` |
| 4 | Version 1 |
| 5 | One to four pages, starting at zero |
| 6–7 | Row gap and column gap, each 0–24 |
| Each cell | Page, row, role, destination, share, required facts, forbidden facts |

Page and row numbers are consecutive, with rows restarting at zero on each
page. A destination of 255 marks a field. A link goes from the main page to
a detail page or from a detail page to the main page. Each link ID has one
destination across all variants. Shares range from one to eight. Visible
cells divide the remaining row width in proportion to their shares.

The contract permits 1–16 fields, 0–16 links and 0–4 Boolean facts. A cell
is visible if all its required facts are true and all its forbidden facts
are false. The two masks must be disjoint. Both readers check every fact
combination. Each reachable page needs content and distinct visible roles.
The main page must retain the required fields. Every detail page must be
reachable in some variant and have a return link whenever it is reachable.

Run `./rift check --core` for native validation, geometry and the installed
consumer. With Bun, `bun test tests/panel.test.ts` checks the author and
the same fixture. Neither TypeScript nor Bun is needed by the C++ library.
