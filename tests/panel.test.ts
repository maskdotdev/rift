import {expect, test} from "bun:test";
import {compilePanel} from "../tools/panel.ts";

const roles = {
  fields: ["primary", "secondary", "detail"], links: ["more", "back"],
  facts: ["wide", "details"], required: ["primary"],
} as const;
const card = {
  rowGap: 6, columnGap: 8,
  pages: [
    [
      [{field: "primary", share: 2}, {field: "secondary", when: ["wide"]}],
      [{field: "secondary", unless: ["wide"]}],
      [{link: "more", to: 1, when: ["details"]}],
    ],
    [[{field: "detail", when: ["details"]}], [{link: "back", to: 0, when: ["details"]}]],
  ],
} as const;

test("the native fixture and the TypeScript card encode the same rows and actions", () => {
  expect([...compilePanel(roles, card)]).toEqual([
    82,80,78,76,1,2,6,8,
    0,0,0,255,2,0,0, 0,0,1,255,1,1,0, 0,1,1,255,1,0,1,
    0,2,0,1,1,2,0, 1,0,2,255,1,2,0, 1,1,1,0,1,2,0,
  ]);
});
test("reject missing roles, conflicting predicates, traps, and out-of-range input", () => {
  for (const bad of [
    {rowGap: 25}, {columnGap: -1}, {pages: []},
    {pages: [[[{field: "bogus"}]]]}, {pages: [[[{field: "primary", share: 1.5}]]]},
    {pages: [[[{field: "primary", when: ["missing"]}]]]},
    {pages: [[[{field: "primary", when: ["wide"], unless: ["wide"]}]]]},
    {pages: [[[{field: "primary", when: ["wide"]}]]]},
    {pages: [[[{field: "primary"}, {field: "primary", when: ["wide"]}]]]},
    {pages: [[[{field: "primary"}], [{link: "more", to: 1}]]]},
    {pages: [card.pages[0], [[{field: "detail"}]]]},
    {pages: [[[...card.pages[0][0], {link: "more", to: 1}]], card.pages[1]]},
    {pages: [[Array(25).fill({field: "primary"})]]},
  ]) expect(() => compilePanel(roles, {...card,...bad} as typeof card)).toThrow();
});

test("a missing row cannot turn into a native row number gap", () => {
  const rows: {field: "primary" | "secondary"}[][] = [[{field: "primary"}]];
  rows[2] = [{field: "secondary"}];
  expect(() => compilePanel(roles, {...card, pages: [rows]})).toThrow();
});

test("one role keeps its destination even across mutually exclusive conditions", () => {
  const detail = [[{field: "detail"}], [{link: "back", to: 0}]] as const;
  const rows = [[{field: "primary"}], [
    {link: "more", to: 1, when: ["wide"]}, {link: "more", to: 2, unless: ["wide"]},
  ]] as const;
  expect(() => compilePanel(roles, {...card, pages: [rows, detail, detail]})).toThrow();
});
