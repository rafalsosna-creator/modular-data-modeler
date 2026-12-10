# Implementation roadmap

1. Reproduce the unmodified pgModeler v2.0.1 build on Windows MSYS2 UCRT64; document exact dependencies, build commands and runtime deployment. Do not assume official source-build instructions match the installed MSYS2 package.
2. Inspect source classes and tests for table/relationship forms, generated name patterns, relationship objects, table and relationship renderers, routing, serialization and undo/redo. Record actual file paths and extension points. Investigate nonphysical membership edges, graphical endpoint indirection and compatible persistence before implementation.
3. Isolate methodology naming, classification and validation logic in testable classes. Implement module types, namespace forest, PK/FK naming, ownership/descriptive/reference semantics, mandatory, path exceptions and direct membership. Separate physical FK direction from structural direction.
4. Implement simplified module and relationship authoring, including creation of both from a type-first drag to empty canvas. Retain original editors for advanced use. Derive paths from structural parents and resolve namespace-only graphical reference targets to the nearest data-bearing ancestor.
5. Implement configurable rendering: selective column filtering, role-only labels, custom endpoint glyphs, open-square membership edges, graphical endpoint indirection and optional module type styling. Preserve manual routing and layout.
6. Verify standard DBM round trips in upstream and modified builds, SQL generation, constraint behavior, rename propagation, undo/redo and layout retention.
7. Package a Windows build and matching GPL source. Retain upstream notices and attribution.

## Acceptance examples
- cus_ -> cus_ (reference), cus__ (ownership).
- usr_ with role created/changed -> usr_created / usr_changed.
- per_ with ownership and role responsible -> per__responsible.
- Ownership defaults to mandatory and always cascades on delete, including optional and outside-path ownership.
- Descriptive FK points from described artifact to its direct dictionary/enum namespace child. The outline triangle at the artifact is sufficient, for both mandatory and optional FK; no square or path-exception stroke is rendered. A non-ownership FK to an external dictionary/enum is Reference. Ownership never adds a redundant square.
- Direct path equality is checked, not prefix matching. Non-root modules have one structural parent; cycles and conflicting parents are reported.
- Outside-path Ownership retains physical semantics but does not define the namespace; Reference and Descriptive have no path marker. Descriptive is always structural.
- Membership edges terminate in an open square at the direct child boundary on any side, generate no FK or SQL, and have no optionality or path-exception markers; namespace-only modules contain only their PK.
- Graphical reference to cus_attribute_m resolves to customer.cus_ when customer is its nearest non-_m ancestor; nested namespace-only chains also resolve; missing ancestor is rejected.
- After selecting Module membership, Ownership or Descriptive, dragging from an existing module to empty canvas opens a new module form at the drop point. The path is precomputed from the starting module's full mnemonic for an in-path structural relationship. With Ownership the new module holds the FK. With Descriptive the starting artifact holds the FK to the new dictionary or enum. Membership adds no FK.
- A Reference drag leaves namespace selection independent. Confirming a valid drag creates both objects in one undoable edit. Canceling or failing validation leaves the model untouched.
- Hiding key columns changes presentation only; FK endpoint routing still works.
- No role means no label; all eight physical relationship variants plus open-square membership are distinguishable without color. Triangular glyph bases touch the rendered FK-containing entity boundary in every orientation.
- Standard pgModeler can read the physical model; test whether graphical indirection and membership routes can be retained without changing its file format.
- Existing positions and manually edited routes survive save/reopen and relevant model updates; document unavoidable limitations.
- Moving a structural parent propagates path changes to descendants and identifies dependent physical renames for review.

## Open decisions and risks
Confirm ordinary reference/descriptive defaults, exact technical-column filtering rules, default business table suffix, PK types and enum/dictionary templates, and any constraints on composite keys. Validate detailed behavior of descriptive relationships through namespace indirection and multiple parallel structural candidates. Determine compatible persistence of explicitly approved path exceptions and graphical endpoint overrides when inference is insufficient. Verify exact glyph dimensions and routing behavior against the notation specification; orientation and symbol order are agreed. Validate source and compilation before estimating implementation effort. No plugin requirement: prefer focused direct modifications.
