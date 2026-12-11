# Agent instructions — Modular Data Modeler

This branch is based on upstream pgModeler v2.0.1. Read docs/mdm/methodology.md, docs/mdm/relationship-notation.md and docs/mdm/roadmap.md before changes.

- Preserve upstream GPL licensing and attribution.
- Keep upstream develop untouched; use the modular-data-modeling branch for this project.
- Prefer small direct C++/Qt changes over a plugin plus core patches. Isolate methodology-specific rules; avoid broad refactors.
- Preserve standard DBM compatibility, SQL semantics, model validation, undo/redo and persisted diagram layout.
- Use Module terminology. Every table is a module; _m denotes namespace-only modules.
- Treat Ownership and Descriptive as structural by default. Their outside-path variants retain semantic meaning without defining hierarchy. Reference is associative. An ordinary FK to a dictionary/enum outside the immediate path is Reference unless explicitly marked as detached Descriptive. Module membership defines hierarchy without generating SQL; render an open square at the direct child boundary.
- Keep structural direction, physical FK direction and graphical endpoints distinct. Descriptive structure runs opposite to its FK. Resolve graphical references to _m through ancestors; never manufacture FK constraints to namespace-only tables.
- Validate immediate path equality, unique structural parents and absence of cycles. Do not silently approve accidental path mismatches.
- Derive semantics from physical names and constraints when possible; avoid custom serialized metadata. Investigate compatible persistence where inference cannot recover explicit intent or graphical endpoints.
- Render the agreed monochrome symbols. The triangle base touches the FK-containing entity boundary. Use an outline triangle for Descriptive and a filled triangle for Ownership. Draw the optional circle next to the glyph and the outside-path stroke before the circle or glyph. The open square is exclusive to Module membership. Membership squares have no optionality or path-exception markers. Preserve manual routes.
- Do not silently invent unconfirmed naming defaults or business rules.
- Establish a reproducible unmodified Windows UCRT64 build before modifying source. Verify actual code paths and tests, then implement incrementally with tests and separate commits.
- Do not claim successful compilation, packaging or compatibility without executing the corresponding checks.
