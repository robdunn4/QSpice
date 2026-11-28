#pragma once

#include <SchItemBase.h> // SchItemBase::TextKind

// Context strategy for inline text editing (SchEditText).
//
// The spec called for "a base class with subclasses for different
// contexts", and that's what this is -- but deliberately NOT as
// subclasses of the editor item itself. There are two independent axes
// here: the DECORATION STYLE (full 9-point anchor grid vs. a single
// anchor point) and the CONTEXT BEHAVIOR (which right-click menu, what
// is/isn't legal in this field). Folding both into one inheritance tree
// means "SPICE directive with full grid" and "ref designator with full
// grid" become two separate editor subclasses differing only in menu
// contents, each carrying its own copy of the anchor-grid geometry.
//
// Splitting it this way keeps all the fiddly shared geometry in exactly
// one place (SchEditText) and leaves these context classes as small,
// near-data descriptions. Which one applies to a given element comes
// from the element's SchItemBase::textKind() -- see schEditTextCtxFor().
//
// Instances are stateless and shared -- each concrete context has a
// single function-local static instance (see the accessors at the
// bottom), so items just return a pointer to the one that applies.
class SchEditTextCtx {
public:
  virtual ~SchEditTextCtx() = default;

  // Whether Shift+Enter inserts a newline. Plain Enter always commits
  // the edit regardless (per spec); where this is false, Shift+Enter
  // does nothing at all rather than committing, so a stray Shift can't
  // silently end an edit.
  virtual bool allowsMultiLine() const { return false; }

  // Whether the editor shows the full 9-point clickable anchor grid
  // (4 corners + 4 edge midpoints + center) or only the single active
  // anchor point. NOTE: only the single-point case is implemented so
  // far -- this flag is already honored by the item's decoration code,
  // but the full grid itself (and click-to-reanchor) is the next step,
  // so a context returning true currently still draws just the one
  // active point.
  virtual bool showsFullAnchorGrid() const { return false; }

  // Whether the grid's CENTER point HIDES the text: a pin label's does
  // (centered both ways is how a pin's label is hidden -- see
  // SchItemPin::labelVisible()), so picking it is confirmed first.
  virtual bool centerAnchorHides() const { return false; }

  // Whether a space -- typed, or in pasted text -- goes in as "_". A
  // name (a net label, a pin label) cannot hold one.
  virtual bool spacesToUnderscores() const { return false; }
};

// SPICE directives, comments, and symbol attribute text (reference
// designators, values) -- multi-line capable, full anchor grid.
class SchEditTextCtxDirective : public SchEditTextCtx {
public:
  bool allowsMultiLine() const override { return true; }
  bool showsFullAnchorGrid() const override { return true; }
};

// Net names -- single line, single anchor point (per spec: "some will
// display only the anchor point (e.g. node labels)").
class SchEditTextCtxNetName : public SchEditTextCtx {
public:
  bool spacesToUnderscores() const override { return true; }
};

// A hierarchical block pin's label -- single line, the anchor grid, its
// center confirmed first (it hides the label).
class SchEditTextCtxPinLabel : public SchEditTextCtx {
public:
  bool showsFullAnchorGrid() const override { return true; }
  bool centerAnchorHides() const override { return true; }
  bool spacesToUnderscores() const override { return true; }
};

inline const SchEditTextCtx *schEditTextCtxDirective() {
  static const SchEditTextCtxDirective ctx;
  return &ctx;
}

inline const SchEditTextCtx *schEditTextCtxNetName() {
  static const SchEditTextCtxNetName ctx;
  return &ctx;
}

inline const SchEditTextCtx *schEditTextCtxPinLabel() {
  static const SchEditTextCtxPinLabel ctx;
  return &ctx;
}

// The editing context for a kind of text; null for TextKind::None (not
// text-editable). The items only say what KIND of text they are -- they
// live in SchRender, which knows nothing about editing.
inline const SchEditTextCtx *
schEditTextCtxFor(sch::render::SchItemBase::TextKind kind) {
  switch (kind) {
  case sch::render::SchItemBase::TextKind::Directive:
    return schEditTextCtxDirective();
  case sch::render::SchItemBase::TextKind::NetName:
    return schEditTextCtxNetName();
  case sch::render::SchItemBase::TextKind::PinLabel:
    return schEditTextCtxPinLabel();
  case sch::render::SchItemBase::TextKind::None:
    break;
  }
  return nullptr;
}
