# Agent instructions — Modular Data Modeler

This branch is based on upstream pgModeler v2.0.1. Read docs/mdm/methodology.md and docs/mdm/roadmap.md before changes.

- Preserve upstream GPL licensing and attribution.
- Keep upstream develop untouched; use the modular-data-modeling branch for this project.
- Prefer small direct C++/Qt changes over a plugin plus core patches. Isolate methodology-specific rules; avoid broad refactors.
- Preserve standard DBM compatibility, SQL semantics, model validation, undo/redo and persisted diagram layout.
- Derive semantics from physical names and constraints when possible; avoid custom serialized metadata.
- Do not silently invent unconfirmed naming defaults, glyph geometry or business rules.
- Establish a reproducible unmodified Windows UCRT64 build before modifying source. Verify actual code paths and tests, then implement incrementally with tests and separate commits.
- Do not claim successful compilation, packaging or compatibility without executing the corresponding checks.
