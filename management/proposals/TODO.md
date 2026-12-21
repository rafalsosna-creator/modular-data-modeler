# TODO

## 1. Extend change tracking for additional declarations

Status `Proposal`

Extend the register to cover additional column expressions and declarative objects listed in the editor guide. Preserve the affected object's original identity and migration instructions across edits and rebases.

Affects [3 Change register](https://github.com/rafalsosna-creator/modular-data-modeler/blob/modular-data-modeling/management/FEATURES.md#3-change-register). [Approved target for the register](https://github.com/rafalsosna-creator/modular-data-modeler/blob/modular-data-modeling/docs/mdm/methodology.md#approved-target-for-the-register)

## 2. Verify DBM interoperability and layout retention

Status `Proposal`

Run the documented round-trip checks between the upstream editor and Modular Data Modeler. Confirm how the saved model preserves schema definitions, manual routes, graphical endpoints and membership behavior.

Affects [1 Model authoring](https://github.com/rafalsosna-creator/modular-data-modeler/blob/modular-data-modeling/management/FEATURES.md#1-model-authoring) and [2.2 Layout and relationship notation](https://github.com/rafalsosna-creator/modular-data-modeler/blob/modular-data-modeling/management/FEATURES.md#22-layout-and-relationship-notation). [Archived implementation roadmap](../archive/roadmap.md) · [Archived technical plan](../archive/technical-plan.md#5-regression-checks-and-acceptance-criteria)

## 3. Support project-defined CHECK presets

Status `Proposal`

Allow users to choose a reusable CHECK definition from a project-specific list in the Modeler. A selected definition creates a regular custom constraint with the `_c` suffix.

Affects [1.3 Columns and table editing](https://github.com/rafalsosna-creator/modular-data-modeler/blob/modular-data-modeling/management/FEATURES.md#13-columns-and-table-editing). [CHECK authoring](https://github.com/rafalsosna-creator/modular-data-modeler/blob/modular-data-modeling/docs/mdm/methodology.md#check-authoring)

## 4. Add deterministic diagram arrangement commands

Status `Proposal`

Add Arrange Namespace and Arrange Diagram using the editor-independent [diagram layout guidelines](https://gitlab.com/ai-apps3782749/standard-app/-/blob/develop/platform/docs/data-model/RELATIONSHIP_NOTATION.md#semi-automatic-arrangement). Affects [2.2 Layout and relationship notation](https://github.com/rafalsosna-creator/modular-data-modeler/blob/modular-data-modeling/management/FEATURES.md#22-layout-and-relationship-notation).
