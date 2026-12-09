# Implementation roadmap

1. Reproduce the unmodified pgModeler v2.0.1 build on Windows MSYS2 UCRT64; document exact dependencies, build commands and runtime deployment. Do not assume official source-build instructions match the installed MSYS2 package.
2. Inspect source classes and tests for table/relationship forms, generated name patterns, relationship objects, table and relationship renderers, routing, serialization and undo/redo. Record actual file paths and extension points.
3. Isolate methodology naming and validation logic in testable classes. Implement module types and namespace hierarchy, PK and FK naming, ownership and mandatory semantics.
4. Implement simplified module and relationship authoring. Retain the original editors for advanced use.
5. Implement configurable rendering: selective column filtering, role-only labels, custom endpoint glyphs and optional module type styling. Preserve manual routing and layout.
6. Verify standard DBM round trips in upstream and modified builds, SQL generation, constraint behavior, rename propagation, undo/redo and layout retention.
7. Package a Windows build and matching GPL source. Retain upstream notices and attribution.

## Acceptance examples
- cus_ -> cus_ (reference), cus__ (ownership).
- usr_ with role created/changed -> usr_created / usr_changed.
- per_ with ownership and role responsible -> per__responsible.
- Ownership defaults to mandatory and always cascades on delete, including optional ownership.
- Hiding key columns changes presentation only; FK endpoint routing still works.
- No role means no label; mandatory and ownership are visible without color or labels.
- Models remain readable by standard pgModeler.
- Existing positions and manually edited routes survive save/reopen and relevant model updates; document unavoidable limitations.

## Open decisions
Confirm ordinary reference defaults, exact technical-column filtering rules, default business table suffix, PK types and enum/dictionary templates, precise glyph geometry, and any constraints on composite keys. Validate source and compilation before estimating implementation effort. No plugin requirement: prefer focused direct modifications.
