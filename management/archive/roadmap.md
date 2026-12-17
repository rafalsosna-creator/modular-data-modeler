# Implementation roadmap

Use the [Standard App modeling method](https://gitlab.com/ai-apps3782749/standard-app/-/blob/develop/platform/docs/data-model/MODULAR_DATA_MODELING.md) and [diagram notation](https://gitlab.com/ai-apps3782749/standard-app/-/blob/develop/platform/docs/data-model/RELATIONSHIP_NOTATION.md) as the specification for these implementation checks.

1. Reproduce the unmodified pgModeler v2.0.1 build on Windows MSYS2 UCRT64; document exact dependencies, build commands and runtime deployment. Do not assume official source-build instructions match the installed MSYS2 package.
2. Inspect source classes and tests for table/relationship forms, generated name patterns, relationship objects, table and relationship renderers, routing, serialization and undo/redo. Record actual file paths and extension points. Investigate nonphysical membership edges, graphical endpoint indirection and compatible persistence before implementation.
3. Isolate methodology naming, classification and validation logic in testable classes. Implement module types, namespace forest, PK/FK naming, ownership/descriptive/reference semantics, mandatory, path exceptions and direct membership. Separate physical FK direction from structural direction.
4. Implement simplified module and relationship authoring, including creation of both from a type-first drag to empty canvas. Retain original editors for advanced use. Derive paths from structural parents and resolve namespace-only graphical reference targets to the nearest data-bearing ancestor.
5. Implement configurable rendering: selective column filtering, role-only labels, custom endpoint glyphs, open-square membership edges, graphical endpoint indirection and optional module type styling. Preserve manual routing and layout.
6. Verify standard DBM round trips in upstream and modified builds, SQL generation, constraint behavior, rename propagation, undo/redo and layout retention.
7. Package a Windows build and matching GPL source. Retain upstream notices and attribution.

## Approved migration and MAM work

- Align editor verification and forms with the [MAM rules](https://gitlab.com/ai-apps3782749/standard-app/-/blob/develop/platform/docs/data-model/MODEL_AUTOMATION.md). Check AC naming and definitions, dedicated FK index adoption, and effectivity with required, nullable and absent structural Owners. Verify that a second pass produces no changes to a compliant model.
- Extend the register to the additional declarative object and column operations. Exercise cancellation, restoration, sequence ordering and instructions with edited baselines.
- Store the project ID, migration baseline and root visibility in DBM. Derive synchronization scope from local root tables and support explicit root mnemonics in batch. Verify older files and round trips through the supported editor.
- Implement [Migration Projection](https://github.com/rafalsosna-creator/modular-data-modeler/blob/modular-data-modeling/docs/mdm/migration-projection.md) in the dialog and batch entry point. Test connection parameters and JSON, project and history verification, declared scope and External verification, Reset layout, Update collision and rebase cases, retry after partial errors, and Save versus discard. Verify that the skill can invoke and read the batch result.

## Acceptance examples
- cus_ -> cus_ (reference), cus__ (ownership).
- usr_ with role created/changed -> usr_created / usr_changed.
- per_ with ownership and role responsible -> per__responsible.
- Ownership and Descriptive default to mandatory. Reference defaults to optional. Ownership always cascades on delete, including optional and outside-path Ownership.
- A Descriptive FK points to a dictionary or enum that is a direct namespace child and integral logical part of the described module. Its outline triangle stays at the described module. Ordinary FKs to catalogs elsewhere are Reference.
- Direct path equality is checked, not prefix matching. Non-root modules have one structural parent; cycles and conflicting parents are reported.
- Outside-path Ownership has a menu and toolbar icon and retains its FK semantics without defining the namespace. A displaced structural Ownership gains the outside-path stroke. A displaced Descriptive keeps its FK and becomes Reference. When opening older models, classify catalog FKs by their current path, including any with a legacy `@d:` alias.
- Membership edges can connect any two modules in the same schema. They terminate in an open square at the direct child boundary on any side, generate no FK or SQL, and have no optionality or path-exception markers. Language extensions (`_l`) belong to their main module and are outside the membership hierarchy.
- Graphical reference to cus_attribute_m resolves to customer.cus_ when customer is its nearest non-_m ancestor; nested namespace-only chains also resolve; missing ancestor is rejected.
- After selecting Module membership, Ownership or Descriptive, dragging from an existing module to empty canvas opens a new module form at the drop point. The path is precomputed from the starting module's full mnemonic for an in-path structural relationship. With Ownership the new module holds the FK. With Descriptive the starting artifact holds the FK to the new dictionary or enum. Membership adds no FK.
- A Reference drag leaves namespace selection independent. Confirming a valid drag creates both objects in one undoable edit. Canceling or failing validation leaves the model untouched.
- Hiding key columns changes presentation only; FK endpoint routing still works.
- Hide the label when the role is empty. All eight physical relationship variants and open-square membership are distinguishable without color. Triangular glyph bases touch the rendered FK-containing entity boundary in every orientation.
- Standard pgModeler can read the physical model; test whether graphical indirection and membership routes can be retained without changing its file format.
- Existing positions and manually edited routes survive save/reopen and relevant model updates; document unavoidable limitations.
- Moving a structural parent propagates path changes to descendants, their language extensions and dependent keys.
- Table type selects a standard PK type and column template. The register template contains creation audit, with last-change audit initially disabled. Translation checkboxes start clear and preserve selected fields' SQL types. Translated fields are nullable.

## Open decisions and risks
Verify the editor's generated names, templates and technical-column display against the Standard App specification. Confirm the editor's handling of unsupported composite relationships. Validate direct-child Descriptive classification and multiple parallel structural candidates. Determine compatible persistence of explicitly approved path exceptions and graphical endpoint overrides when inference is insufficient. Verify exact glyph dimensions and routing behavior against the notation specification. Orientation and symbol order are agreed. Validate source and compilation before estimating implementation effort. Prefer focused direct modifications.
