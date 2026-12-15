# Modular Data Modeler guide

Modular Data Modeler is an editor for the [Standard App Modular Data Modeling standard](../../../standard-app/platform/docs/data-model/MODULAR_DATA_MODELING.md), based on pgModeler Community v2.0.1. This guide covers authoring, layout and DBM behavior. The links to Standard App use a sibling checkout named `standard-app`. The canonical documents are maintained under `platform/docs/data-model/` in the [Standard App repository](https://gitlab.com/ai-apps3782749/standard-app).

## Implementation compatibility

The [physical naming convention](../../../standard-app/platform/docs/data-model/NAMING_CONVENTIONS.md) uses an underscore between the namespace path and the local camelCase module name. For example, path `cus` and name `contactType` give `cus_contactType_d` for a dictionary. Descriptive column names also use camelCase, as in `activeFlag`.

The [roadmap](roadmap.md) tracks behavior that needs to be brought into line with the standard. Older models may encode a detached Descriptive selection using an `@d:` FK-column alias. Standard App classifies ordinary FKs to catalogs outside the immediate path as Reference.

## Verify an MDM diagram

Opening a diagram runs MDM verification on tables identified by their physical key columns. In a hand-authored table, put the conventional key column first and use the exact key types and table name for the module kind. The editor adds a missing single-column PK and derives missing physical FKs from convention-named columns when each target is unambiguous. The resulting constraints create the diagram relationships. An explicit namespace endpoint still depends on the modeled relationship intent.

The pass repairs names and standard constraints where the definition is clear. It reuses an equivalent simple FK index when exactly one qualifies, including an index previously named with `_i`. The dedicated index uses `<fkConstraintName>_f`. Unresolved collisions, ambiguous definitions and checks that need domain input stay in the report. An existing standard effectivity exclusion is synchronized with its Ownership FKs. The choice to enable a new effectivity exclusion or single-bound UNIQUE stays in the design.

The verification report opens when the diagram has unresolved issues or verification applied repairs. Open **Edit → MDM verification** to see **Remaining problems** and **Applied changes** from the last pass. **Check again** runs the verification again and refreshes both tabs. Repairs apply in memory without an undo entry. Save the diagram to persist them. In an `_l` table, every translated field is nullable. The owner key, language code and creation audit pair remain required, and the change audit pair remains nullable. Deployment installs the [system language-code CHECK](../../../standard-app/platform/docs/data-model/MULTILINGUAL_DATA.md#language-catalog-and-main-language) after migrations. Review any custom referential actions in the report.

## Record migration intent

Use **Edit → Change register** while working in `changes.dbm`. The editor tracks table and column changes from the draft's starting state and keeps each changed table's original column sequence. Tracked operations cover table and column additions, removals and renames, plus column type, type parameters, NOT NULL and custom UNIQUE, CHECK and EXCLUDE. New columns follow the surviving original columns.

Select an operation and choose **Edit instruction** to explain any data conversion, backfill, cleanup or dependency. **Add instruction** creates a free entry even when the schema has no changes. Use **Move up** and **Move down** to arrange changes and free instructions together. **Show inactive** reveals canceled or temporarily suspended operations kept with the draft. Select a table deletion and choose **Restore table** to restore its saved definition and nested changes when its name and dependencies are available.

Save the draft with its register. Archive the exact tested draft before using **Clear register** in the revision being promoted. This action uses the current diagram as the new migration baseline. Follow the [migration authoring and archival workflow](../../../standard-app/platform/docs/data-model/MODELING_AND_MIGRATIONS.md#migration-authoring-and-archival).

## Root modules

Use **Root modules** in the diagram properties to add, rename or remove hidden namespace roots by name and mnemonic. The first root configured for a diagram takes existing data-bearing modules without a parent. Adding further roots leaves those modules in place. If a module uses a root from another PostgreSQL schema, the editor creates a hidden `_m` with the same name and mnemonic in the module's schema. Membership adds no foreign key. Renaming a root updates the paths and keys of its descendants. Removing a root moves its direct children to the top level. These edits can be undone.

In **New module**, select a root in **Namespace** when creating a data-bearing module without another parent. Select **No root module** to give the new module an empty path and make it a root of its own. The diagram remembers the last choice and restores it when reopening the `.dbm`. An ordinary top-level `_m` keeps its own hierarchy. Click the table name to change or clear the root of a top-level data-bearing module. The editor updates its descendants and their keys in the same edit.

## Authoring

The editor derives a module's identity and hierarchy from the physical table name and declared primary key.

Use **Description** below the mnemonic in the module form, below **Type** in the External form or below **Optional** in the MDM column form to record diagram notes. Saving the `.dbm` stores the notes alongside the diagram layout and restores them on reopen. SQL export and structural comparison use the physical definition. Use the advanced editors to edit SQL comments.

Choose a relationship kind before connecting endpoints. The editor preselects **Mandatory** for Ownership and Descriptive and leaves it clear for Reference. When editing an existing FK, the form shows its current nullability. Enter a role when it is needed. Use **Ownership outside path** to keep namespace selection independent of the owner. Module membership has no FK fields. Use the advanced native editors for other physical settings.

### Create a module by dragging a relationship

Choose the relationship kind directly from the diagram toolbar icons and drag from an existing module to an empty point on the diagram. On release, open the new module form with the relationship kind and starting module already selected. Show the proposed table and PK names as the user enters the module name, local mnemonic and purpose. Place the new module at the drop point when the user confirms.

For Module membership, Descriptive and structural Ownership, the starting module is the structural parent. Set the new module's path to the parent's full mnemonic. For example, dragging from `cus_attribute_m` with full mnemonic `cusatr` gives the new module the path `cusatr`. Reference and **Ownership outside path** allow the user to select the new module's namespace independently. Outside-path Ownership uses a stroke in its menu and toolbar icon.

| Kind | FK for this gesture |
| --- | --- |
| Module membership | Groups any two modules in the namespace without an FK. Either endpoint may be Business, Dictionary, Enum, Register or Namespace. A language extension (`_l`) belongs to its main module. |
| Ownership | The new module contains the FK. The editor resolves the target using the [standard endpoint rules](../../../standard-app/platform/docs/data-model/MODULAR_DATA_MODELING.md#graphical-and-physical-endpoints). |
| Descriptive | The starting module contains the FK. It references the new dictionary or enum module. |
| Reference | The starting module contains the FK. It references the new target. |

Confirmation creates both the new module and the relationship as one undoable edit. Canceling the form discards the preview. When either part fails validation, keep the form available for correction and leave the model as it was before the drag.

### Connect or reconnect existing modules

Choose the relationship kind and release the drag over an existing module to connect the two modules. To change either end of an existing MDM relationship, hold **Alt** and drag the end to another module. For an FK, confirm its optionality and role. The editor derives Module membership from the updated path without creating an FK.

Click the optional circle to make the FK mandatory. Click the same spot next to the FK glyph to make it optional again.

Adding or reconnecting a structural relationship moves the child into the new parent's path. Recompute the table names and key identifiers of its descendants and update the MDM foreign keys that depend on the moved modules. Record the change as one undoable edit. After a move, use the [standard relationship classification](../../../standard-app/platform/docs/data-model/MODULAR_DATA_MODELING.md#relationships-and-hierarchy) to review relationships whose paths changed. Move an existing membership by reconnecting its edge.

If a catalog already has a Descriptive link from a different parent, the editor asks you to remove that relationship before adding the new one.

Dropping an FK relationship end on empty canvas with **Alt**, or deleting the relationship, removes the FK constraint and its dedicated index. When the editor removes the FK column, it drops that column from each editable `UNIQUE` constraint. It removes any `UNIQUE` constraint left with zero columns. It retains a shared column where another model object still needs it.

Deleting an individual module also removes its relationships, folded dictionaries (`_d`), folded enums (`_e`) and the language extensions of all removed modules in one undoable edit. Expanded dictionaries and enums stay in the model. Surviving direct descendants of removed modules move to the default root, where applicable, or become top-level modules.

Click the label to edit it on the diagram. You can also add or edit it in relationship properties. The optional label supplies the FK column suffix. The editor updates the FK column, constraint and dedicated index names. The label uses white, upright text and follows the line beside the FK symbol.

An MDM relationship uses the name of its FK constraint. If several schemas reuse that name, the model disambiguates the relationship names with a numeric suffix. The editor synchronizes the name after FK edits, undo, redo and model load.

### Create a standalone module

Choose **New module** on the diagram toolbar. The radio buttons are ordered Business, Dictionary, Enum, Register, Translation and Namespace. The standalone form selects Business by default. When creating through Module membership, the form defaults to Business and offers all five module types. It omits Translation. Other relationship forms enable compatible types and omit Translation when it is unavailable. Enter the name and local mnemonic and choose a parent for a new independent module. The form derives the PK type and previews the table and key names.

The form previews key types and table columns. See the [standard field templates](../../../standard-app/platform/docs/data-model/DATA_TYPES.md#standard-columns-by-table-kind) and [key types](../../../standard-app/platform/docs/data-model/DATA_TYPES.md#primary-and-foreign-key-types). The last-change audit selection starts checked for Business and clear for Register. For audit user columns, the editor uses the PK type of `stdusr` when the identity module is present and `bigint` otherwise. The migration workflow derives audit FKs and their indexes from those columns. Existing audit FKs can stay in a physical model, and their relationships stay off the diagram.

New dictionaries preselect `description`, `ordinal` and `activeFlag`. The editor creates `<id>_ordinal_u` on `ordinal` when it adds the standard column, and removes that key when the column is removed. In the table editor, the first three tabs are **Columns**, **Standard columns** and **General**.

Business and dictionary modules can use `effectiveDate` and `expiryDate` or `effectiveDati` and `expiryDati`. Choose one family and include its columns independently. Set **NOT NULL** beside any included column in the module form or the **Standard columns** tab. With one bound, **UNIQUE** is on by default and creates `<id>_<columnName>_u` on that column alone. With both bounds, **No overlap** is on by default for a new pair. It adds the GiST constraint `<id>_effectivnes_e` and partitions the comparison by every physical Ownership FK, including outside-path owners. With no owners, the check applies across the table. Adding, removing or rewiring an ownership relationship updates the generated constraint. Changing the selected bounds removes the standard constraint for the previous selection and applies the option for the new selection. The generated `daterange` includes both dates. The generated `tstzrange` includes the start and excludes the end. See the [effectivity standard](../../../standard-app/platform/docs/data-model/DATA_TYPES.md#effectivity-windows-and-date-fields).

For **Translation**, select the main table and choose its text fields. The list starts clear. The editor uses `varchar(35)` for `languageCode` and copies the selected fields' type, length and collation. Translated text columns are nullable, including when their main fields are required. Applying edits to an existing language extension makes its selected translated columns nullable. These edits can be undone. See the [language extension standard](../../../standard-app/platform/docs/data-model/MULTILINGUAL_DATA.md) for the generated structure.

Click the table name in the header or the mnemonic in the footer to edit the module name and mnemonic. A mnemonic change updates descendants, language extensions and affected keys as one undoable edit.

### Work with External tables

Choose **External** on the diagram toolbar next to **New module**. An External table represents a table deployed and maintained by its owner. The diagram keeps a local definition with a single column that serves as its primary key.

In **Manual**, select the PostgreSQL schema, enter the local camelCase **Name** and provide a **Mnemonic** that matches `[a-z][a-z0-9]{2}`. Leave **Path** empty or enter a sequence of complete three-character mnemonics. The path can refer to a parent outside the diagram. Local root-module changes and renames leave the External table's path and key intact. Choose a **Type** to set the suffix and the PK type.

| Type | Suffix | PK type |
| --- | --- | --- |
| Business | None | `bigint` |
| Dictionary | `_d` | `integer` |
| Enum | `_e` | `smallint` |
| Register | `_r` | `bigint` |

The form names the key `<path><mnemonic>_` and previews the physical definition. Use **Description** and **Primary key description** to document the table and key in the diagram.

In **Import from DBM**, browse for a `.dbm` or enter its path and choose **Read source**. You can reopen a recent source from the file selector. Reading a file successfully adds it to the External import history even if you close the form without importing a table.

The list derives the hierarchy from physical table names and declared primary keys. It shows each parent before its descendants and sorts siblings by local name. Labels use the physical name and mnemonic, such as `std_user [usr]`. Namespace tables (`_m`) remain visible for navigation and language extensions (`_l`) are omitted. A row is unavailable for import when it represents a namespace, is marked **Imported**, conflicts with an existing qualified name or fails MDM validation. The status shows the reason for an invalid definition. An eligible table declares a single-column primary key as its first column, with the expected name and type.

Import copies the qualified table name, the PK column definition and the diagram descriptions of the table and key. Additional source columns, relationships and indexes stay in the source model. If the schema is missing locally, the editor creates an empty schema entry to retain the qualified name. Import leaves the source file untouched.

Click an External table's name or mnemonic to edit its local definition. Double-click elsewhere on a linked External table or choose **Open source diagram** from its context menu to open the source in the same window. If the file is already open, the editor activates its tab. It selects and centers the source table when present. Closing the source tab or losing access to the file leaves the local snapshot and its FKs available.

In **Properties**, use **Source DBM** to edit the path, browse for another model or clear the source link. Enter an absolute path or a path relative to the saved local diagram. **Open** follows the saved link. Confirm the form to apply a source change. The change is undoable and preserves the local table and its FK definitions. The `.dbm` metadata stores the qualified source table name and uses a relative path when both files are on the same drive on Windows.

Use an External table as the target of **Reference** or **Ownership outside path**. The local table holds the FK column, constraint and dedicated index. Outside-path Ownership uses `ON DELETE CASCADE`. Changing the External table's **Path**, **Name**, **Mnemonic** or **Type** detaches the source unless you enter a new source in the same edit. A definition change recomputes dependent local FK column names and types, constraint names and index names. The kind, role and mandatory setting are retained. The change is one undoable operation. A conflict leaves the previous definition in place. Description edits keep the source link and the existing key definitions.

SQL export includes the local FKs and indexes and omits the External table's DDL. Apply the owner's migrations before deploying dependent FKs. End-to-end schema comparison requires a build that includes the comparison module.

### Add a column

Use **New → Column** from a data-bearing module's context menu. Enter a camelCase name, choose a standard PostgreSQL type and set **Optional**. The default type is `varchar`, with an optional maximum length in characters. For `numeric` you can set precision and scale. Type directly in the empty parameter fields. Leave the length or precision blank for an unrestricted type. `time` and `timestamptz` use the standard's default precision. Use **Advanced** for settings such as a default expression. You can also add columns from the table editor's **Columns** tab.

On the diagram, click an editable field's marker to toggle its optionality. Click its name or type to open the form for all three settings. Use the table's **Standard columns** tab to configure which standard fields are included.

## Diagram display

The module header shows the table name. The footer shows the local lowercase mnemonic on the left in the same font. Business modules, dictionaries (`_d`), enums (`_e`) and registers (`_r`) show **L** on the right. The icon is outlined before a language extension exists and filled when it exists. Foldable catalogs show their control immediately to the left of **L**. Namespace modules (`_m`) have no translation control. External tables show the table name in the header and italic *External* at the right of the footer. The footer replaces column pagination for MDM modules. Follow the [standard legend](../../../standard-app/platform/docs/data-model/RELATIONSHIP_NOTATION.md) for relationship symbols and role labels.

### CHECK, EXCLUDE and UNIQUE constraints

The editor numbers `CHECK`, `EXCLUDE` and `UNIQUE` together for each module, starting at 1 in constraint-name order. Column numbers appear at the right of the row. For hidden FK columns, the numbers appear beside the relationship symbol on the side that holds the constraint. A folded Descriptive link shows them on the inline row. Table numbers use the column text color and table background. Numbers next to relationships use the relationship label color and diagram background. Hovering draws an outline in the number's color at each occurrence and keeps the background intact.

When a catalog hides its standard columns, the associated standard constraints and their numbers are also hidden. The editor numbers the remaining visible constraints in name order.

The list sits below the columns and starts with a divider. For standard MDM names, it displays the camelCase component between the module ID and the type suffix. At the right, `C`, `E` or `U` identifies the kind. A recognized preset label appears immediately before that letter. The tooltip shows the full physical name, constraint type and SQL definition. Click a number or list entry to open the existing editor. **Delete** removes a constraint after confirmation. The editor renumbers the remaining entries after edits, including undo and redo.

For local tables, double-click an empty area of the header or body to open the table editor. Right-click a column, constraint, folded catalog row or relationship line to open the clicked item's menu and preserve the current selection. The menu actions target the clicked item even when another object is selected. Right-click the table header or canvas to open the selection's menu. With an empty selection, right-click the table header or body to open the table menu. Dragging an unselected table moves it without selecting the table or drawing a selection rectangle.

Use the context menu on an open-square **Module membership** line to reset its route or remove it. Use **Ctrl**+click to toggle a column, folded catalog row, physical FK line or constraint in the selection. For a constraint, use its row or its number inside the table. To build a constraint, select columns and FK lines from one module, then use **New → Unique (UK)**, **Check** or **Exclude** in the selection's context menu. The dialog previews the full name as you type its camelCase label. Drag the selected columns to order them for a unique key.

CHECK presets cover at most one, exactly one, all or none, and at least one non-null value. **Valid period** compares two `date` or two `timestamptz` columns. For a standard effective/expiry pair, the editor uses the effective field as the lower bound. For other names it uses selection order. **Custom** opens the native expression editor with the selected column names separated by commas.

EXCLUDE offers **No overlap** for two compatible bounds of the same PostgreSQL type. For example, select `effectiveDate` and `expiryDate` for a `daterange`, or `effectiveDati` and `expiryDati` for a `tstzrange`. The editor builds a `[)` range and compares it with `&&` in a GiST constraint. With no additional keys, the constraint applies across the table. Any remaining eligible selected columns or FK fields partition the constraint by equality. If scalar keys need `btree_gist`, the editor adds the extension to the model in the same undoable operation. **Custom** opens the native editor with the selected columns as exclusion elements. Standard PostgreSQL comparison and range operators are available from the operator selector. Exports omit executable operator DDL for the system operators, and `.dbm` stores the native references needed to open the model in standard pgModeler.

The editor derives column references from unique keys, the PostgreSQL expression tree, explicit exclusion columns and the exclusion predicate. It recognizes presets from the stored definitions. The standard `.dbm` stores the physical constraints.

### Manual layout

A dictionary or enum with only standard columns and a Descriptive link to its direct parent can be folded into that parent. Click the dictionary or enum symbol next to **L** in the catalog footer. The parent displays the local module name and adds `.label` when the Descriptive link has a label. Click that name to edit the catalog table. Click the marker on the left to toggle FK optionality. The catalog symbol and **L** sit at the right of the folded row. Click the catalog symbol to unfold the catalog to the right of its parent. The editor routes the Descriptive line again with standard automatic routing. The folded state is saved as diagram layout. Standalone catalog boxes hide their standard fields when all are present. If some are omitted, the boxes show the standard fields that are present. Audit fields stay hidden.

Use **Delete** from a folded catalog row's context menu, as with a column. **Ctrl**+click selects several rows for deletion. Deleting the last folded Descriptive link removes the catalog and its language extension in the same undoable edit, provided any other dependencies have been removed. The edit removes their keys, indexes, owned sequences, grants and derived relationship lines. Deleting a Descriptive line from an expanded catalog keeps the table. When a structural change gives a folded catalog or language extension a new path, the editor updates its physical names according to the same naming rules.

Module titles align to the left. Choose **New → Language extension** from the module's context menu to create its `_l` table. Click **L** in the module footer or a folded catalog row to create or edit the extension. Use **Remove language extension** in that dialog to delete the table. Undo restores the table and its fields. Language extensions and their relationship lines stay off the diagram.

The register and namespace headers carry ledger and folder icons, respectively. Namespace-only modules display the folder icon by itself.

Drag any edge or corner to resize a table. The pointer shows the available direction when it reaches the resize area. The opposite edge stays in place, and the table retains enough space for its visible fields. Removing a column or constraint preserves the module's current size, including after saving and reopening. Adding either expands the table only when more space is needed. With object alignment enabled, placing or moving a table snaps its position. Resizing snaps the dragged edges where the minimum table size permits it.

Automatic routing avoids tables and looks for free anchors and paths alongside existing lines. It prefers a straight route with clearance. Orthogonal crossings remain possible. Drag the line to reroute it near the pointer. The router can change the table sides used by either anchor. Dragging one endpoint pins it at the chosen position. The other anchor can slide or change edges. When a table moves or changes size and a bent link cannot become straight, the router keeps both former anchors if a clear route is available. If only one anchor can be kept, it prefers the one on the stationary table. With object alignment enabled, automatically repositioned anchors snap along the available edge wherever there is a usable grid point. Hold **Shift** and drag to adjust one orthogonal segment. Double-click the line with **Ctrl** to restore automatic routing. **Alt** changes the table at the dragged endpoint.

When dragging the whole line, both anchors move relative to their starting positions. Anchors use a fixed clearance from rounded corners regardless of the table's size.

Manual sizes, anchors and routes can be undone and redone. Saving records the visible Membership and FK routes, including automatic routes. Reopening restores their geometry while both endpoints are unchanged. Moving a table or requesting a reroute updates the affected routes. The DBM stores the extra layout, diagram descriptions and External source links in an XML comment. The physical definition uses the standard DBM format. Standard pgModeler can open the model and may omit the diagram metadata when saving it.

For application model versioning and deployment, follow the [Standard App modeling and migration workflow](../../../standard-app/platform/docs/data-model/MODELING_AND_MIGRATIONS.md).
