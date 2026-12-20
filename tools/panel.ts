// Optional authoring helper for <rift/panel.hpp>. All names are resolved here.
// Only bounded numeric records reach the host. No JavaScript runtime is needed.
export type PanelRoles = {
  fields: readonly string[];
  links: readonly string[];
  facts: readonly string[];
  required?: readonly string[];
};

type Cell<R extends PanelRoles> = {
  share?: number;
  when?: readonly R["facts"][number][];
  unless?: readonly R["facts"][number][];
} & ({ field: R["fields"][number] } | { link: R["links"][number]; to: number });

export type Panel<R extends PanelRoles> = {
  rowGap: number;
  columnGap: number;
  pages: readonly (readonly (readonly Cell<R>[])[])[];
};

function check(ok: boolean, message: string): asserts ok {
  if (!ok) throw new Error("Rift panel: " + message);
}

function bound(value: number, min: number, max: number, name: string) {
  check(Number.isInteger(value) && value >= min && value <= max, name + " out of range");
  return value;
}

function sequence<T>(values: readonly T[], min: number, max: number, name: string) {
  check(Array.isArray(values), name + " must be an array");
  bound(values.length, min, max, name);
  // Array.map and flatMap silently skip holes, creating gaps in row IDs.
  for (let i = 0; i < values.length; i++) check(i in values, "missing " + name + " entry");
  return values;
}

function index(roles: readonly string[], name: string) {
  const id = roles.indexOf(name);
  check(id >= 0, "unknown role " + name);
  return id;
}

function mask(roles: readonly string[], names: readonly string[] = []) {
  return names.reduce((bits, name) => bits | (1 << index(roles, name)), 0);
}

export function compilePanel<const R extends PanelRoles>(roles: R, panel: Panel<R>): Uint8Array {
  const {fields, links, facts} = roles;
  for (const names of [sequence(fields, 1, 16, "fields"), sequence(links, 0, 16, "links"),
    sequence(facts, 0, 4, "facts")]) {
    check(names.every(n => typeof n === "string" && n.length > 0) &&
      new Set(names).size === names.length, "invalid or duplicate role");
  }
  const required = mask(fields, roles.required);
  const count = sequence(panel.pages, 1, 4, "pages").length;
  const out = [82,80,78,76,1,count,
    bound(panel.rowGap, 0, 24, "rowGap"), bound(panel.columnGap, 0, 24, "columnGap")];
  const targets = new Map<number, number>();
  const pages = panel.pages.map((rows, page) => sequence(rows, 1, 24, "rows").flatMap((row, number) => {
    return sequence(row, 1, 24, "cells").map(cell => {
      check(out.length < 8 + 24 * 7, "more than 24 cells");
      const when = mask(facts, cell.when), unless = mask(facts, cell.unless);
      check(!(when & unless), "contradictory conditions");
      let id: number, target = 255;
      if ("field" in cell) {
        check(!("link" in cell || "to" in cell), "field cannot navigate");
        id = index(fields, cell.field);
      } else {
        id = index(links, cell.link);
        target = bound(cell.to, 0, count - 1, "destination");
        check((page === 0) !== (target === 0), "links must open a detail page or return");
        check(!targets.has(id) || targets.get(id) === target, "link changes destination");
        targets.set(id, target);
      }
      out.push(page, number, id, target, bound(cell.share ?? 1, 1, 8, "share"), when, unless);
      return {id, target, when, unless};
    });
  }));

  // Check every supported fact combination, as the native loader does.
  const reached = new Set<number>();
  for (let variant = 0; variant < 1 << facts.length; ++variant) {
    const visible = pages.map(cells => cells.filter(c =>
      (variant & c.when) === c.when && !(variant & c.unless)));
    visible.forEach((cells, page) => {
      if (page && !visible[0].some(c => c.target === page)) return;
      reached.add(page);
      let content = 0, actions = 0;
      for (const {id, target} of cells) {
        const bit = 1 << id;
        check(!((target === 255 ? content : actions) & bit), "duplicate role on page " + page);
        if (target === 255) content |= bit;
        else actions |= bit;
      }
      check(content !== 0, "blank page");
      check(page ? actions !== 0 : (content & required) === required, "missing return or required field");
    });
  }
  check(reached.size === count, "unreachable page");
  return Uint8Array.from(out);
}
