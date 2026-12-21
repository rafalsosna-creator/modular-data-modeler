# Agent instructions — Modular Data Modeler

This branch is based on upstream pgModeler v2.0.1. Read the [editor guide](docs/mdm/methodology.md), [archived implementation roadmap](https://github.com/rafalsosna-creator/modular-data-modeler/blob/management/management/archive/roadmap.md) and [Standard App modeling method](../standard-app/platform/docs/data-model/MODULAR_DATA_MODELING.md) before changes.

In the AI Apps workspace, follow the shared [Development Management process](../development-management/README.md). Keep the numbered [feature list](management/FEATURES.md) and [user guide](management/USER_GUIDE.md) with the code on the version branch. Use the project's `management` branch for [proposals](https://github.com/rafalsosna-creator/modular-data-modeler/blob/management/management/proposals/TODO.md), [tasks in implementation](https://github.com/rafalsosna-creator/modular-data-modeler/blob/management/management/tasks/IMPLEMENTATION.md) and the [release index](https://github.com/rafalsosna-creator/modular-data-modeler/blob/management/management/releases/RELEASES.md). Use `git worktree list` to locate the local `management` checkout. You can also read the local release index with `git show management:management/releases/RELEASES.md`.

Commit completed changes to development records on the local `management` branch and push them to the corresponding remote `management` branch. Use `task/*` branches for work on code, models, tests, and versioned documentation.

- Preserve upstream GPL licensing and attribution.
- Keep upstream develop untouched; use the modular-data-modeling branch for this project.
- Prefer small direct C++/Qt changes over a plugin plus core patches. Isolate methodology-specific rules; avoid broad refactors.
- Preserve standard DBM compatibility, SQL semantics, model validation, undo/redo and persisted diagram layout.
- Implement the Standard App module, relationship and namespace rules. Keep structural relationships, physical FKs and graphical endpoints distinct in the editor and its serialization.
- Derive semantics from physical names and constraints when possible; avoid custom serialized metadata. Investigate compatible persistence where inference cannot recover explicit intent or graphical endpoints.
- Implement the [Standard App diagram notation](../standard-app/platform/docs/data-model/RELATIONSHIP_NOTATION.md) and preserve manual routes.
- Do not silently invent unconfirmed naming defaults or business rules.
- Establish a reproducible unmodified Windows UCRT64 build before modifying source. Verify actual code paths and tests, then implement incrementally with tests and separate commits.
- After each change, run focused tests for the changed behavior and affected dependencies. Run the full suite before a release or on request.
- Use Qt `offscreen` by default. Use onscreen checks for diagram interactions and relationship routing. See the [Windows testing guide](docs/mdm/windows-ucrt64-build.md#5-qt-tests).
- Do not claim successful compilation, packaging or compatibility without executing the corresponding checks.
