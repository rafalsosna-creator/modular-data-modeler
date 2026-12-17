# Modular Data Modeler guide

Modular Data Modeler is an editor for the [Standard App Modular Data Modeling standard](../../../standard-app/platform/docs/data-model/MODULAR_DATA_MODELING.md), based on pgModeler Community v2.0.1. This guide covers authoring, layout and DBM behavior. The links to Standard App use a sibling checkout named `standard-app`. The canonical documents are maintained under `platform/docs/data-model/` in the [Standard App repository](https://gitlab.com/ai-apps3782749/standard-app).

## Implementation compatibility

The [physical naming convention](../../../standard-app/platform/docs/data-model/NAMING_CONVENTIONS.md) uses an underscore between the namespace path and the local camelCase module name. For example, path `cus` and name `contactType` give `cus_contactType_d` for a dictionary. Descriptive column names also use camelCase, as in `activeFlag`.

Track current proposals in the [project TODO](https://github.com/rafalsosna-creator/modular-data-modeler/blob/management/management/proposals/TODO.md). The [archived roadmap](https://github.com/rafalsosna-creator/modular-data-modeler/blob/management/management/archive/roadmap.md) records the original plan. The **Approved target** sections describe changes that are still to be implemented. Older models may encode a detached Descriptive selection using an `@d:` FK-column alias. Standard App classifies ordinary FKs to catalogs outside the immediate path as Reference.

## Verify an MDM diagram

Opening a diagram runs MDM verification on tables identified by their physical key columns. The editor moves a recognized local PK column to the first position and keeps the relative order of the other columns. Creating a module or restoring its column order from the change register keeps the PK first. Use the conventional key name and exact type in a hand-authored table. The editor also adds a missing single-column PK when it can identify the key and derives missing physical FKs when each target is unambiguous. The resulting constraints create the diagram relationships. An explicit namespace endpoint still depends on the modeled relationship intent.

In the current editor, the pass repairs names and standard constraints where the definition is clear. It reuses an equivalent simple FK index when exactly one qualifies, including an index previously named with `_i`. The dedicated index uses `<fkConstraintName>_f`. Unresolved collisions, ambiguous definitions and checks that need domain input stay in the report. An existing standard effectivity exclusion is synchronized with its Ownership FKs. The choice to enable a new effectivity exclusion or single-bound UNIQUE stays in the design.

The verification report opens when the diagram has unresolved issues or verification applied repairs. Open **Edit → MDM verification** to see **Remaining problems** and **Applied changes** from the last pass. **Check again** runs the verification again and refreshes both tabs. Repairs apply in memory without an undo entry. Save the diagram to persist them. In an `_l` table, every translated field is nullable. The owner key, language code and creation audit pair remain required, and the change audit pair remains nullable. Deployment installs the [system language-code CHECK](../../../standard-app/platform/docs/data-model/MULTILINGUAL_DATA.md#language-catalog-and-main-language) after migrations. Review any custom referential actions in the report.

### Approved target for MAM

Apply the same [MAM rules](../../../standard-app/platform/docs/data-model/MODEL_AUTOMATION.md) in the editor and database. On open and on demand, derive automatic objects from the diagram's table and column declarations, verify their current definitions, and repair unambiguous definitions and names. Report each repair and unresolved problem. Skip drawing audit FK relationships. The database handles audit FKs when the local user table is absent from the model and computes language checks from deployment configuration. The editor recognizes their automatic names and reserves the automatic suffixes in declarative forms.

In each schema and parent path, the module's local name and mnemonic are each unique across all table kinds. Language extensions share their main module's identity. The editor rejects collisions when adding, renaming or moving modules. MAM reports existing collisions for manual resolution and skips repairs to the affected modules.

PK and FK names stay unchanged. Automatic UNIQUE, CHECK and EXCLUDE use `_au`, `_ac` and `_ae`. Declarative UNIQUE and EXCLUDE use `_u` and `_e`. All CHECK names are local to the table. MAM renames legacy automatic names such as `stdusrseshiscre_description_nonBlank_ac` to `description_nonBlank_ac`. Use `_sc` for standard presets and `_c` for custom expressions. A copied CHECK on a translated column keeps its source name and suffix. Match a dedicated FK index by its physical definition and adopt an equivalent single-column `_i` index under the `_f` name. Keep distinct indexes, such as expression or partial indexes. Use the platform [constraint and index rules](../../../standard-app/platform/docs/data-model/CONSTRAINTS_AND_INDEXES.md) for all standard definitions and owner selection.

## Record migration intent

Open **Change register** from the bottom bar beside **Objects** while working in `changes.dbm`. The right panel shows one card per change or standalone instruction. A change card indicates whether an instruction is present. Double-click a card to see full details and edit its migration instruction. The editor tracks table and column changes from the draft's starting state and keeps each changed table's original column sequence. Tracked operations cover table and column additions, removals and renames, plus column type, type parameters, NOT NULL and custom UNIQUE, CHECK and EXCLUDE. New columns follow the surviving original columns.

Double-click a card to add, edit or remove its migration instruction. The toolbar icons add an instruction and move the selected card up or down. **Show inactive** reveals canceled or temporarily suspended operations kept with the draft. Use the yellow curved arrow on a card to restore a deleted declaration or revert a supported change. A column restored to an existing table returns to its baseline position. A restored main table brings back its saved language extension. Restoration is one model edit and supports **Ctrl+Z** and **Ctrl+Y**. A new table has a single addition card covering its complete declaration.

The card details show when the entry was created and when its migration instruction last changed, including for standalone instructions. Editing or removing an attached instruction updates only its instruction time. Moving a card preserves both times. The diagram stores timestamps in UTC to the minute and the editor shows them in local time. A dash indicates a timestamp that has never been recorded.

Click **New**, **Draft**, or **↳ Draft** in the footer of a new table or on its addition card to toggle its own draft flag. **New** uses the green addition color. Both draft statuses are gray. **↳ Draft** means the table inherits its draft status from an ancestor in its namespace. An existing table in that namespace blocks marking the ancestor as a draft. The diagram saves the explicit flag in the change register and derives the inherited status from the current namespace. Reset and Update clear the flag when the table becomes existing. The migration skill omits deferred tables and their FK dependencies from the migration scope.

On a new column, click the green **N** or gray **D** at the right of its diagram row, before the other icons. The matching card uses **New column** and **Draft column**. Columns of new and existing tables support this control. Primary keys and managed audit fields follow the table definition. The table footer aligns its migration status before the other footer icons. The register keeps a column's draft flag when its name changes and clears it when the projection establishes that column. The migration skill defers the column and new objects that depend on it.

Restore an incoming relationship from the card for its deleted FK column in the referring table. If its unique compatible target is in the register, this also restores the target. Restoring a table directly leaves the incoming relationships available individually in the register. A competing live name blocks restoration.

Audit columns and their relationships are managed fields. The table editor exposes audit columns for inspection. The change register and diagram omit them.

After testing the migration, archive the exact tested `changes.dbm` with its register. Reset a copy of that draft against a new Migration Projection built from the tested migrations and save the result as `current.dbm`. When the working draft contains deferred tables or newer edits, use Update to bring the working draft forward. [Migration authoring and archival workflow](../../../standard-app/platform/docs/data-model/MODELING_AND_MIGRATIONS.md#migration-authoring-and-archival)

### Approved target for the register

Track project declarations with migration intent. Extend the register to column defaults and generated expressions, independent indexes, domains, business sequences, materialized views and declared technical trigger bindings. Track domain additions, renames, edits and removals, including dependencies and original identity. For declared CHECKs, track both `_sc` and `_c` sources. MAM-owned objects, including copies of those CHECKs in `_l`, stay outside the register. Keep the original identities and column order. Record explicit migration intent on each operation or as a standalone instruction. Preserve manual ordering and inspection of inactive entries. [Register specification](../../../standard-app/platform/docs/data-model/MODELING_AND_MIGRATIONS.md#model-change-register)

### Reset and Update

Use [Migration Projection](migration-projection.md) to compare the diagram against migrations. Reset aligns project declarations and clears the register. Update rebases the draft and keeps applicable pending operations and instructions. Both entry points derive scope from root namespace tables. Batch callers can also request additional root mnemonics from the projection.

## Root modules

Create a root with **New module** by selecting **Namespace (_m)** and **No root module**. The **Root modules** tab in the diagram properties lists all local top-level namespace tables with their mnemonic and diagram visibility. Use the eye icon on a root to hide it and its membership lines. Use the visibility checkbox in **Root modules** to show it again. Save the diagram to persist this setting. Older roots marked as default roots start hidden unless the diagram specifies their visibility.

In **New module**, select a root in **Namespace** when creating a data-bearing module without another parent. Select **No root module** to give the new module an empty path and make it a root of its own. The diagram remembers the last choice and restores it when reopening the `.dbm`. An ordinary top-level `_m` keeps its own hierarchy. Click the table name to change or clear the root of a top-level data-bearing module. The editor updates its descendants and their keys in the same edit.

Reset and Update derive their scope from the local root namespace tables. Batch callers can request additional roots by mnemonic. See [diagram settings for Migration Projection](migration-projection.md#diagram-settings).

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

Use **Change relationship type** in the context menu of a Membership, Ownership or Reference link. Switching between Ownership and Reference keeps the FK column, its data, nullability and label. Converting a physical link to Membership removes the FK and its column. Converting Membership to a physical link adds an FK from the child toward its parent. The existing namespace path determines which markers appear after the conversion. Descriptive links keep their own context actions.

Dropping an FK relationship end on empty canvas with **Alt**, or deleting the relationship, removes the FK constraint and its dedicated index. When the editor removes the FK column, it drops that column from each editable `UNIQUE` constraint. It removes any `UNIQUE` constraint left with zero columns. It retains a shared column where another model object still needs it.

Deleting an individual module also removes its relationships, folded dictionaries (`_d`), folded enums (`_e`) and the language extensions of all removed modules in one undoable edit. Expanded dictionaries and enums stay in the model. Surviving direct descendants of removed modules move to the default root, where applicable, or become top-level modules.

Click the label to edit it on the diagram. You can also add or edit it in relationship properties. The optional label supplies the FK column suffix. The editor updates the FK column, constraint and dedicated index names. The label uses white, upright text and follows the line beside the FK symbol.

An MDM relationship uses the name of its FK constraint. If several schemas reuse that name, the model disambiguates the relationship names with a numeric suffix. The editor synchronizes the name after FK edits, undo, redo and model load.

### Create a standalone module

Choose **New module** on the diagram toolbar. The radio buttons are ordered Business, Dictionary, Enum, Register, Translation and Namespace. The standalone form selects Business by default. When creating through Module membership, the form defaults to Business and offers all five module types. It omits Translation. Other relationship forms enable compatible types and omit Translation when it is unavailable. Enter the name and local mnemonic and choose a parent for a new independent module. The form derives the PK type and previews the table and key names.

The form previews key types and table columns. See the [standard field templates](../../../standard-app/platform/docs/data-model/DATA_TYPES.md#standard-columns-by-table-kind) and [key types](../../../standard-app/platform/docs/data-model/DATA_TYPES.md#primary-and-foreign-key-types). The last-change audit selection starts checked for Business and clear for Register. For audit user columns, the editor uses the PK type of `stdusr` when the identity module is present and `bigint` otherwise. The migration workflow derives audit FKs and their indexes from those columns. Existing audit FKs can stay in a physical model, and their relationships stay off the diagram.

In the current editor, new dictionaries preselect `description`, `ordinal` and `activeFlag`. The editor creates `<id>_ordinal_u` on `ordinal` when it adds the standard column, and removes that key when the column is removed. In the table editor, the first three tabs are **Columns**, **Standard columns** and **General**.

In the current editor, business and dictionary modules can use `effectiveDate` and `expiryDate` or `effectiveDati` and `expiryDati`. Choose one family and include its columns independently. Set **NOT NULL** beside any included column in the module form or the **Standard columns** tab. With one bound, **UNIQUE** is on by default and creates `<id>_<columnName>_u` on that column alone. With both bounds, **No overlap** is on by default for a new pair. It adds the GiST constraint `<id>_effectivnes_e` and partitions the comparison by every physical Ownership FK, including outside-path owners. With no owners, the check applies across the table. Adding, removing or rewiring an ownership relationship updates the generated constraint. Changing the selected bounds removes the standard constraint for the previous selection and applies the option for the new selection. The generated `daterange` includes both dates. The generated `tstzrange` includes the start and excludes the end. See the [effectivity standard](../../../standard-app/platform/docs/data-model/DATA_TYPES.md#effectivity-windows-and-date-fields).

In the approved forms, choosing standard effectivity columns always enables the corresponding AC. One bound creates a UNIQUE with the column name as the name member. Two bounds of the same family create `<id>_noOverlap_ae`. The exclusion uses the required structural Owner when one qualifies and otherwise applies across the table. The user can set nullability on each bound. The form rejects mixed families and multiple pairs.

Templates add the required case-sensitive `code` to enums. The approved forms supply automatic UNIQUE constraints on enum `code` and `label`, dictionary `name` and dictionary `ordinal` when present, and the standard language-extension keys. Use the [dictionary, enum and translation rules](../../../standard-app/platform/docs/data-model/CONSTRAINTS_AND_INDEXES.md) for the name and label keys. The language-code CHECK is database-managed.

For **Translation**, select the main table and choose its text fields. The list starts clear. The editor uses `varchar(35)` for `languageCode` and copies the selected fields' type, length and collation. Translated text columns are nullable, including when their main fields are required. Applying edits to an existing language extension makes its selected translated columns nullable. These edits can be undone. See the [language extension standard](../../../standard-app/platform/docs/data-model/MULTILINGUAL_DATA.md) for the generated structure.

Click the table name in the header or the mnemonic in the footer to edit the module name and mnemonic. A mnemonic change updates descendants, language extensions and affected keys as one undoable edit.

The same editor can switch between Business and Register while retaining the module mnemonic and namespace. Those two types expose the type selector.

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

### Domains and column types

The approved target treats domains as declared schema objects in the domain editor, the type picker and the change register. Show Platform and project domains by their schema-qualified name. Platform domains use the `st` prefix. Resolve the domain definition before applying a dependent column declaration during Reset or Update. The Platform standard defines [the domain contract and proposed initial catalogue](../../../standard-app/platform/docs/data-model/DATA_TYPES.md#domains).

## Diagram display

The module header shows the table name. Table column labels use PostgreSQL's short names `varchar`, `timestamptz` and `timestamp`, retaining length, precision and array dimensions. SQL and DBM serialization use the declared types. The footer shows the local lowercase mnemonic on the left in the same font. Business modules, dictionaries (`_d`), enums (`_e`) and registers (`_r`) show **L** on the right. The icon is outlined before a language extension exists and filled when it exists. Foldable catalogs show their control immediately to the left of **L**. Namespace modules (`_m`) have no translation control. External tables show the table name in the header and italic *External* at the right of the footer. The footer replaces column pagination for MDM modules. Follow the [standard legend](../../../standard-app/platform/docs/data-model/RELATIONSHIP_NOTATION.md) for relationship symbols and role labels.

### CHECK, EXCLUDE and UNIQUE constraints

For a UNIQUE on one selected column, propose the column's name as the name member. For declared UNIQUE and EXCLUDE, retain the module ID prefix and the `_u` or `_e` suffix. Reserve automatic names for MAM-managed definitions.

The editor numbers `CHECK`, `EXCLUDE` and `UNIQUE` together for each module, starting at 1 in constraint-name order. Column numbers appear at the right of the row. For hidden FK columns, the numbers appear beside the relationship symbol on the side that holds the constraint. A folded Descriptive link shows them on the inline row. Table numbers use the column text color and table background. Numbers next to relationships use the relationship label color and diagram background. Hovering draws an outline in the number's color at each occurrence and keeps the background intact.

When a catalog hides its standard columns, the associated standard constraints and their numbers are also hidden. The editor numbers the remaining visible constraints in name order.

The list sits below the columns and starts with a divider. For standard MDM names, it displays the camelCase component between the module ID and the type suffix. At the right, `C`, `E` or `U` identifies the kind. A recognized preset label appears immediately before that letter. The tooltip shows the full physical name, constraint type and SQL definition. Click a number or list entry to open the existing editor. Drag a number or list entry to move the table. **Delete** removes a constraint after confirmation. The editor renumbers the remaining entries after edits, including undo and redo. The module diagram shows column and constraint rows. Indexes and other artifacts are available in the table editor.

For local tables, double-click an empty area of the header or body to open the table editor. Right-click a column, constraint, folded catalog row or relationship line to open the clicked item's menu and preserve the current selection. The menu actions target the clicked item even when another object is selected. Right-click the table header or canvas to open the selection's menu. With an empty selection, right-click the table header or body to open the table menu. Dragging an unselected table moves it without selecting the table or drawing a selection rectangle.

Use the context menu on an open-square **Module membership** line to reset its route or remove it. Use **Ctrl**+click to toggle a column, folded catalog row, physical FK line or constraint in the selection. For a constraint, use its row or its number inside the table. To build a constraint, select columns and FK lines from one module, then use **New → Unique (UK)**, **Check** or **Exclude** in the selection's context menu. The dialog previews the full name as you type its camelCase label. Drag the selected columns to order them for a unique key.

CHECK presets cover at most one, exactly one, all or none, and at least one non-null value. **Valid period** compares two `date` or two `timestamptz` columns. For a standard effective/expiry pair, the editor uses the effective field as the lower bound. For other names it uses selection order. **Custom** opens the native expression editor with the selected column names separated by commas.

EXCLUDE offers **No overlap** for two compatible bounds of the same PostgreSQL type. For example, select `effectiveDate` and `expiryDate` for a `daterange`, or `effectiveDati` and `expiryDati` for a `tstzrange`. The editor builds a `[)` range and compares it with `&&` in a GiST constraint. With no additional keys, the constraint applies across the table. Any remaining eligible selected columns or FK fields partition the constraint by equality. If scalar keys need `btree_gist`, the editor adds the extension to the model in the same undoable operation. **Custom** opens the native editor with the selected columns as exclusion elements. Standard PostgreSQL comparison and range operators are available from the operator selector. Exports omit executable operator DDL for the system operators, and `.dbm` stores the native references needed to open the model in standard pgModeler.

The editor derives column references from unique keys, the PostgreSQL expression tree, explicit exclusion columns and the exclusion predicate. It recognizes presets from the stored definitions. The standard `.dbm` stores the physical constraints.

#### CHECK authoring

Select one or several fields and open the context menu on the selection. The CHECK creator offers the compatible Platform presets and **Custom**. For one column, a preset fills and locks the name. For several columns, enter a name for each CHECK.

Each preset declares its supported column counts and types. Filter the **Standard** dropdown to the current selection. With one column, show matching single-column presets. With several columns, show matching multi-column presets and enforce each preset's exact count or minimum and maximum. A preset declared for both contexts can appear in both when its other requirements are met. For example, **Nonblank text** appears for one text column, presence rules appear for two or more columns, and **Valid period** appears only for two `date` columns or two `timestamptz` columns. Keep **Custom** available for a valid selection.

| Selected fields | Custom | Standard |
| --- | --- | --- |
| One | `<column>_<enteredName>_c` or `<column>__c` with a blank name | `<column>_<presetName>_sc` |
| Several | `<enteredName>_c` | `<enteredName>_sc` |

On confirmation of **Custom**, open the native constraint form on **Expression** with the generated name and the comma-separated selected columns already filled in. The designer chooses the camelCase name member for custom `_c` constraints. The CHECK creator uses table-local names.

The Modeler and database MAM both verify declared `_c` and `_sc` names against the columns referenced by the stored expression. For a multi-column `_sc` with a designer-chosen name, MAM recognizes the preset from its expression. If MAM cannot identify an applicable preset, it switches the suffix to `_c` and reports the rename. MAM preserves the expression and reports name collisions for manual resolution. Constraint rows show the full stored name and its suffix in uppercase. [Platform CHECK name verification](../../../standard-app/platform/docs/data-model/CONSTRAINTS_AND_INDEXES.md#check-name-verification-and-repair)

The add and edit column forms have a **Standard checks** tab for presets that accept a single column of the selected type. Both that tab and the selection-based creator use the same built-in Platform definitions and produce declared `_sc` CHECKs. The catalogue includes the existing presence and valid-period checks, plus **Nonblank text** and **Nonblank single-line text**. A future project-supplied catalogue will produce custom `_c` declarations. [Platform CHECK catalogue](../../../standard-app/platform/docs/data-model/CONSTRAINTS_AND_INDEXES.md#standard-and-custom-declared-checks)

Diagram column labels use `varchar` for `character varying`, `timestamptz` for `timestamp with time zone`, and `timestamp` for `timestamp without time zone`. Labels retain the length or precision, and the saved SQL type retains its original definition.

MAM derives nonblank single-line rules for dictionary `name` and enum `label`, and nonblank rules for their `description` when present. It applies the corresponding mandatory text `_ac` to translations, with the single-line variant for names and labels. Only single-column source CHECKs are eligible for copying to `_l`.

In `_l`, reconcile each inherited `_sc` or `_c` after source name verification. Use the exact corrected name from the source table. Preserve `NULL` for absence and keep the mandatory automatic text check separate from copied CHECKs. The source CHECK is the editable declaration. MAM owns the copies. [Translated column rules](../../../standard-app/platform/docs/data-model/MULTILINGUAL_DATA.md#translated-column-checks)

Verify the [allowed constraint set for language extensions](../../../standard-app/platform/docs/data-model/MULTILINGUAL_DATA.md#allowed-constraints). Report unexpected CHECK, UNIQUE, EXCLUDE or FK constraints in **Remaining problems** and leave them in the model for manual resolution. Remove any copied `_c` or `_sc` whose source no longer exists and record the removal in **Applied changes**.

### Manual layout

A dictionary or enum with only standard columns and a Descriptive link to its direct parent can be folded into that parent. Click the left arrow next to **L** in the catalog footer. The parent displays the local module name and adds `.label` when the Descriptive link has a label. Click that name to edit the catalog table. Click the marker on the left to toggle FK optionality. The catalog symbol and **L** sit at the right of the folded row. Click the catalog symbol to unfold the catalog. The editor restores its saved position relative to the parent or places it to the left when the position is unavailable. It snaps the position to the grid when grid alignment is enabled and routes the Descriptive line again. The folded state and relative position are saved as diagram layout. A catalog displayed as a separate table shows its standard fields. Audit fields stay hidden.

Use **Delete** from a folded catalog row's context menu, as with a column. **Ctrl**+click selects several rows for deletion. Deleting the last folded Descriptive link removes the catalog and its language extension in the same undoable edit, provided any other dependencies have been removed. The edit removes their keys, indexes, owned sequences, grants and derived relationship lines. Deleting a Descriptive line from an expanded catalog keeps the table. When a structural change gives a folded catalog or language extension a new path, the editor updates its physical names according to the same naming rules.

Module titles align to the left. Choose **New → Language extension** from the module's context menu to create its `_l` table. Click **L** in the module footer or a folded catalog row and select the text columns to translate. Click the filled **L** to change the selection. Choose **Remove language extension** in that dialog to remove the `_l` table while keeping the main table and its fields. Undo restores the extension and its fields. Deleting the main table also removes its extension. Restoring the main table from the change register restores that extension as well. Language extensions and their relationship lines stay off the diagram.

The upper-right corner of a module header shows its type. Business uses **B**, Dictionary a framed list, Enum a bulleted list, Register a ledger, Namespace a folder and Translation **L**.

Drag any edge or corner to resize a table. The pointer shows the available direction when it reaches the resize area. The opposite edge stays in place, and the table retains enough space for its visible fields. Removing a column or constraint preserves the module's current size, including after saving and reopening. Adding either expands the table only when more space is needed. With object alignment enabled, placing or moving a table snaps its position. Resizing snaps the dragged edges where the minimum table size permits it.

Automatic routing avoids tables and looks for free anchors and paths alongside existing lines. It prefers a straight route with clearance. Orthogonal crossings remain possible. Drag the line to reroute it near the pointer. The router can change the table sides used by either anchor. Dragging one endpoint pins it at the chosen position. The other anchor can slide or change edges. When a table moves or changes size and a bent link cannot become straight, the router keeps both former anchors if a clear route is available. If only one anchor can be kept, it prefers the one on the stationary table. With object alignment enabled, automatically repositioned anchors snap along the available edge wherever there is a usable grid point. Hold **Shift** and drag to adjust one orthogonal segment. Double-click the line with **Ctrl** to restore automatic routing. **Alt** changes the table at the dragged endpoint.

When dragging the whole line, both anchors move relative to their starting positions. Anchors use a fixed clearance from rounded corners regardless of the table's size.

Manual sizes, anchors and routes can be undone and redone. Saving records the visible Membership and FK routes, including automatic routes. Reopening restores their geometry while both endpoints are unchanged. Moving a table or requesting a reroute updates the affected routes. The DBM stores the extra layout, diagram descriptions and External source links in an XML comment. The physical definition uses the standard DBM format. Standard pgModeler can open the model and may omit the diagram metadata when saving it.

For application model versioning and deployment, follow the [Standard App modeling and migration workflow](../../../standard-app/platform/docs/data-model/MODELING_AND_MIGRATIONS.md).
