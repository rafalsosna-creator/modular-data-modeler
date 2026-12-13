# Modular Data Modeling

Define semantics. Derive technical details.

## Scope
Modular Data Modeler is a derivative of pgModeler Community, initially based on v2.0.1. Adapt the authoring experience to the methodology rather than the database engine. Preserve PostgreSQL physical semantics and standard DBM compatibility.

## Modules and namespace
Use Module instead of Classeton in the new methodology; this is a terminology change, not abandonment of the hierarchical naming method. Every table is a module, including a namespace-only module. Each module has a three-character local mnemonic (alphanumeric, first character not numeric), a name, and a path formed by concatenating ancestor mnemonics. The full mnemonic is path + local mnemonic. The hierarchy is a forest of rooted trees (one tree per root).

A table name consists of the path, separator underscore (when applicable), module name, and applicable purpose suffix. Internal underscores in module names are not additional namespace levels. The primary key is the full mnemonic followed by an underscore (e.g. cus_, per_, cusatr_).

| Suffix | Purpose |
| --- | --- |
| _m | Namespace-only module; empty table with only PK carrying the mnemonic |
| _e | Enum |
| _d | Dictionary |
| _r | Registry/log |
| _l | Language extension within the translated module |
| none | Proposed convention for ordinary business entities; confirm before enforcement |

The legacy _s designation for static namespace modules is intended to be replaced by _m. Do not silently rename existing database objects.

## Relationships: semantics and physical representation

| Kind | Meaning | FK placement | Structural by default |
| --- | --- | --- | --- |
| Ownership | A dependent artifact belongs to its owner | Owned module references owner | Yes |
| Descriptive | Dictionary/enum describes a property, classification or status of an artifact | Described artifact references dictionary/enum | Yes, unless explicitly detached |
| Reference | Association between otherwise independent modules | Referencing module references target | No |
| Module membership | Direct namespace membership; not a physical database relationship | No FK | Always |

A reference or descriptive FK derives its name from the referenced PK, with an optional role suffix. Ownership adds one additional underscore before the role. Examples: cus_, cus__, usr_created, usr_changed, per__responsible. The **Mandatory** checkbox is selected by default for Ownership and Descriptive. Reference starts optional. The checkbox controls FK column nullability, and Ownership always uses ON DELETE CASCADE. Editing an existing relationship shows the current nullability. Do not conflate ownership with identifying relationships or infer it solely from CASCADE.

Classify ownership from the additional underscore immediately after the referenced mnemonic separator. For an ordinary FK to a dictionary or enum, infer structural Descriptive from immediate path equality. **Descriptive outside path** records the user's explicit choice in the existing FK column alias as `@d:`. Other ordinary FKs to external dictionaries and enums are Reference. Ownership takes precedence over both descriptive forms.

### Generated constraint names

Use the StandardApp convention in `platform/docs/data-model/NAMING_CONVENTIONS.md` for PK and FK constraints created by the module form. The PK constraint and its PostgreSQL supporting index share the PK column name `<fullMnemonic>_`.

For an FK constraint, compare the full mnemonic of the physical FK-containing module with the complete FK column name. Round their common prefix down to whole three-character mnemonics. With a shared mnemonic, concatenate the source module's full mnemonic, the number of source mnemonics outside the common prefix (including zero), and the rest of the FK column name. With no shared mnemonic, use `<sourceFullMnemonic>_<fkColumn>`. Preserve role case and reject overlength names instead of truncating them. For example, `cus` and `cusval_status` produce `cus0val_status`, while `cus` and `usr_created` produce `cus_usr_created`. Apply this convention when creating constraints. Existing models keep their stored names.

Each new FK created by the MDM forms gets a dedicated single-column B-tree index with exactly the constraint's computed name. The language extension inserts `_l` after the source mnemonic in both names. PostgreSQL supplies the supporting indexes for PK and UNIQUE constraints.

## Structural relationships and path
The structural hierarchy is a directed forest embedded in the model's relationship graph. Ownership and Descriptive are carriers of structure; Reference is purely associative. A direct module membership edge also carries structure, without a physical FK.

- Ownership: the owned module is normally a direct namespace child of its owner.
- Descriptive: the dictionary or enum normally belongs directly under the described artifact. The structural direction is the reverse of the physical FK direction. The outline triangle lies against the FK-containing artifact, and a transverse stroke identifies an explicitly detached Descriptive link.
- Module membership: a direct namespace child belongs to a parent module; use a line with an open square at the direct child boundary for explicit namespace grouping involving namespace-only modules.
- Reference: no namespace restriction and no path exception marker.

For a structural parent P and child C, C.path must equal P.fullMnemonic. The outside-path variants of Ownership and Descriptive keep their FK semantics and leave the child outside the parent's hierarchy. Both use a transverse stroke. An Ownership FK outside the path still cascades on delete. Mandatory is independent of path membership.

A non-root module has exactly one structural parent; roots have none. Structural cycles are forbidden. Multiple semantic relationships, including multiple owners or consumers of a dictionary, are allowed, but must not introduce competing structural parents. Parallel relationships do not create additional namespace parents merely because they share endpoints. Validate ambiguity rather than inventing a parent. Moving a module to a different structural parent changes its path and the paths of its descendants, with corresponding naming changes; review physical renames and dependencies.

Use **Root modules** in the diagram properties to add, rename or remove hidden namespace roots by name and mnemonic. The first root configured for a diagram takes existing data-bearing modules without a parent. Adding further roots leaves those modules in place. If a module uses a root from another PostgreSQL schema, the editor creates a hidden `_m` with the same name and mnemonic in the module's schema. Membership adds no foreign key. Renaming a root updates the paths and keys of its descendants. Removing a root moves its direct children to the top level. These edits can be undone.

In **New module**, select a root in **Namespace** when creating a data-bearing module without another parent. Select **No root module** to give the new module an empty path and make it a root of its own. The diagram remembers the last choice and restores it when reopening the `.dbm`. An ordinary top-level `_m` keeps its own hierarchy. Hold **Ctrl** and click a table title to change or clear the root of a top-level data-bearing module. The editor updates its descendants and their keys in the same edit.

The intended authoring workflow derives the namespace from structural relationships and membership, while an existing model can be inspected in reverse by reading its names and PKs. An Ownership path exception is a deliberate design choice during authoring; a renderer can derive the marker from actual path mismatch. Do not silently accept accidental path mismatches as intentional exceptions in validation. Determine how to retain explicit exception intent without compromising DBM compatibility.

## Namespace-only modules and graphical indirection
A namespace-only (_m) module may be nested below another module, including a data-bearing module, or act as a root namespace. Its only physical column is its PK; no business records are required. Show direct membership as a line terminating in an open square at the child module boundary, not as a fabricated FK or constraint. Derive membership from the namespace path.

A namespace-only module can serve as the graphical referenced endpoint of a physical relationship, never as the FK-containing endpoint. Resolve the physical referenced table by walking upward through the namespace-only ancestors to the nearest non-_m module. If no such ancestor exists, reject the physical relationship rather than inventing a target. Generate the FK name, nullability and constraints against that actual data-bearing target. No FK may point to a namespace-only table merely to implement a visual connection.

For example, customer (cus) contains cus_attribute_m (cusatr). An owned value module under cus_attribute_m can be graphically connected to that namespace module, but its physical ownership FK is cus__ referencing customer.cus_. The graphical structural parent determines the direct path; the resolved physical parent determines the SQL reference. Apply the same separation of graphical endpoint and physical endpoint when evaluating path rules for relationships involving namespace indirection, and explicitly verify descriptive cases where structural and FK directions differ.

Graphical endpoint choice is not always recoverable uniquely from the physical FK alone. Investigate deterministic inference from path where sufficient, and compatible persistence of graphical endpoint selection and routing where necessary. Never add fake database relationships to carry layout metadata. Retain the ability of standard pgModeler to open and correctly interpret the physical model; document any presentation differences.

## Authoring
Create modules using name, mnemonic, parent/path and purpose, with generated table and PK names. Choose the relationship kind before connecting endpoints. For physical relationships, capture whether the FK is mandatory and an optional role. Ownership and Descriptive offer explicit outside-path variants. Use Reference for other external associations. Membership has no FK options. Derive technical names and constraints automatically. Retain advanced native editors. Ownership defaults to mandatory and its delete action is always CASCADE.

### Create a module by dragging a relationship

Choose the relationship kind directly from the diagram toolbar icons and drag from an existing module to an empty point on the diagram. On release, open the new module form with the relationship kind and starting module already selected. Show the proposed table and PK names as the user enters the module name, local mnemonic and purpose. Place the new module at the drop point when the user confirms.

For Module membership and the structural variants of Descriptive and Ownership, the starting module is the structural parent. Set the new module's path to the parent's full mnemonic. For example, dragging from `cus_attribute_m` with full mnemonic `cusatr` gives the new module the path `cusatr`. Reference, **Ownership outside path** and **Descriptive outside path** allow the user to select the new module's namespace independently. Both outside-path variants have their own icons with a stroke in the relationship menu and toolbar.

| Kind | FK for this gesture |
| --- | --- |
| Module membership | Groups any two modules in the namespace without an FK. Either endpoint may be Business, Dictionary, Enum, Register or Namespace. A language extension (`_l`) belongs to its main module. |
| Ownership | The new module contains the FK. It references the starting module or its resolved data-bearing ancestor if the start is `_m`. |
| Descriptive | The starting module contains the FK. It references the new dictionary or enum module. |
| Reference | The starting module contains the FK. It references the new target as allowed by the physical endpoint rules. |

Confirmation creates both the new module and the relationship as one undoable edit. Canceling the form discards the preview. When either part fails validation, keep the form available for correction and leave the model as it was before the drag.

### Connect or reconnect existing modules

Choose the relationship kind and release the drag over an existing module to connect the two modules. To change either end of an existing MDM relationship, hold **Alt** and drag the end to another module. For an FK, confirm its optionality and role. The editor derives Module membership from the updated path without creating an FK.

Click the optional circle to make the FK mandatory. Click the same spot next to the FK glyph when the circle is absent to make the FK optional.

Adding or reconnecting a structural relationship moves the child into the new parent's path. Recompute the table names and key identifiers of its descendants and update the MDM foreign keys that depend on the moved modules. Record the change as one undoable edit. A displaced Ownership relationship keeps its FK semantics and gains the outside-path stroke. Move an existing membership by reconnecting its edge.

If a catalog already has a Descriptive link from a different parent, the editor asks you to remove that relationship before adding the new one.

A self-link of kind Ownership or Descriptive always uses its detached variant. Dropping an FK relationship end on empty canvas with **Alt**, or deleting the relationship, removes the FK constraint and its dedicated index. When the editor removes the FK column, it drops that column from each editable `UNIQUE` constraint. It removes any `UNIQUE` constraint left with zero columns. It retains a shared column where another model object still needs it.

Deleting an individual module also removes its relationships, folded dictionaries (`_d`), folded enums (`_e`) and the language extensions of all removed modules in one undoable edit. Expanded dictionaries and enums stay in the model. Surviving direct descendants of removed modules move to the default root, where applicable, or become top-level modules.

Hold **Ctrl** and click the label to edit it on the diagram. You can also add or edit it in relationship properties. The optional label supplies the FK column suffix. The editor updates the FK column, constraint and dedicated index names. The label uses white, upright text and follows the line beside the FK symbol.

An MDM relationship uses the name of its FK constraint. If several schemas reuse that name, the model disambiguates the relationship names with a numeric suffix. The editor synchronizes the name after FK edits, undo, redo and model load.

### Create a standalone module

Choose **New module** on the diagram toolbar. The radio buttons are ordered Business, Dictionary, Enum, Register, Translation and Namespace. The standalone form selects Business by default. When creating through Module membership, the form defaults to Business and offers all five module types. It omits Translation. Other relationship forms enable compatible types and omit Translation when it is unavailable. Enter the name and local mnemonic and choose a parent for a new independent module. The form derives the PK type and previews the table and key names.

New dictionaries preselect `description`, `ordinal` and `activeFlag`. In the table editor, the first three tabs are **Columns**, **Standard columns** and **General**.

Business and dictionary modules can add `effectiveDate`, `expiryDate`, `effectiveDati` and `expiryDati` independently. All four start unchecked. Set **NOT NULL** beside any included column in the module form or the **Standard columns** tab. See the [effectivity standard](../../../standard-app/platform/docs/data-model/DATA_TYPES.md#effectivity-windows-and-date-fields) for the types and interval rules.

| Type | PK | Included columns besides the PK | Optional choices |
| --- | --- | --- | --- |
| Business | `bigint` | Creation audit | Last-change audit, initially selected |
| Dictionary (`_d`) | `integer` | `name varchar(120)` with `UNIQUE (name)`, creation and last-change audit | `description varchar` without a length limit, `ordinal` of the same type as the PK, `activeFlag boolean` |
| Enum (`_e`) | `smallint` | `label varchar(60)` | `description text`, `code varchar(30)` |
| Register (`_r`) | `bigint` | Creation audit | Last-change audit, initially clear |
| Translation (`_l`) | `bigint` | Owner FK, `languageCode`, creation and last-change audit | Selected text columns from the main table |
| Namespace (`_m`) | `integer` | None | None |

Audit pairs are selected together. Creation user and timestamp are required, and last-change user and timestamp are nullable. Both timestamps use `timestamptz` with PostgreSQL's default precision. The audit user columns match the PK type of the `stdusr` identity module, and the form creates their FKs and indexes when that module is present. A model without that module receives `bigint` audit user columns, and their references can be attached after the identity is available. Register event time is a domain field that can be added separately when needed.

For **Translation**, select the main table. The form derives the `_l` table name from the main table's name and uses its mnemonic for the `_l_` PK. The required owner FK matches the main PK type, cascades on delete and is indexed. The form makes `languageCode` a required `varchar(35)` and creates a unique constraint over the owner FK and `languageCode`. Configure supported non-main language values in the installation's migration. The checkbox list starts clear and offers text fields from the main table. Each selected column preserves its original type, length, collation and nullability.

Hold **Ctrl** and click the table title to edit the module name and mnemonic. A mnemonic change updates descendants, language extensions and affected keys as one undoable edit.

### Add a column

Use **New → Column** from a data-bearing module's context menu. Enter a camelCase name, choose a standard PostgreSQL type and set **Optional**. The default type is `varchar`, with an optional maximum length in characters. For `numeric` you can set precision and scale. Type directly in the empty parameter fields. Leave the length or precision blank for an unrestricted type. `time` and `timestamptz` use the standard's default precision. Use **Advanced** for settings such as a default expression. You can also add columns from the table editor's **Columns** tab.

On the diagram, click an editable field's marker to toggle its optionality. Click its name or type to open the form for all three settings. Use the table's **Standard columns** tab to configure which standard fields are included.

## Diagram notation
The module header shows the table name. The footer shows the local lowercase mnemonic on the left in the same font. Business modules, dictionaries (`_d`), enums (`_e`) and registers (`_r`) show **L** on the right. The icon is outlined before a language extension exists and filled when it exists. Namespace modules (`_m`) have no translation control. The footer replaces column pagination for MDM modules. Catalog symbols remain in the header or in folded catalog rows. Follow the [standard legend](../../../standard-app/platform/docs/data-model/RELATIONSHIP_NOTATION.md) for relationship symbols and role labels.

### CHECK, EXCLUDE and UNIQUE constraints

The editor numbers `CHECK`, `EXCLUDE` and `UNIQUE` together for each module, starting at 1 in constraint-name order. Column numbers appear at the right of the row. For hidden FK columns, the numbers appear beside the relationship symbol on the side that holds the constraint. A folded Descriptive link shows them on the inline row. Table numbers use the column text color and table background. Numbers next to relationships use the relationship label color and diagram background. Hovering draws an outline in the number's color at each occurrence and keeps the background intact.

The list sits below the columns and starts with a divider. For standard MDM names, it displays the camelCase component between the module ID and the type suffix. At the right, `C`, `E` or `U` identifies the kind. A recognized preset label appears immediately before that letter. The tooltip shows the full physical name, constraint type and SQL definition. Click a number or list entry to open the existing editor. **Delete** removes a constraint after confirmation. The editor renumbers the remaining entries after edits, including undo and redo.

Double-click a table header or empty area inside the table to open its editor. Right-click a column or constraint to open its menu and preserve the current selection. Right-click the table header or canvas to open the selection's menu. With an empty selection, right-click the table header or body to open the table menu. Dragging an unselected table moves it without selecting the table or drawing a selection rectangle.

Use **Ctrl**+click to toggle a column, folded catalog row, physical FK line or constraint in the selection. For a constraint, use its row or its number inside the table. A plain click on a module or relationship leaves it unselected. To build a constraint, select columns and FK lines from one module, then use **New → Unique (UK)**, **Check** or **Exclude** in the selection's context menu. The dialog previews the full name as you type its camelCase label. Drag the selected columns to order them for a unique key.

CHECK presets cover at most one, exactly one, all or none, and at least one non-null value. **Valid period** compares two `date` or two `timestamptz` columns. For a standard effective/expiry pair, the editor uses the effective field as the lower bound. For other names it uses selection order. **Custom** opens the native expression editor with the selected column names separated by commas.

EXCLUDE offers **No overlap** for two compatible bounds of the same PostgreSQL type. The editor builds a `[)` range and compares it with `&&` in a GiST constraint. Any remaining eligible selected columns or FK fields partition the constraint by equality. If scalar keys need `btree_gist`, the editor adds the extension to the model in the same undoable operation. **Custom** opens the native editor with the selected columns as exclusion elements. Standard PostgreSQL comparison and range operators are available from the operator selector. Exports omit executable operator DDL for the system operators, and `.dbm` stores the native references needed to open the model in standard pgModeler.

The editor derives column references from unique keys, the PostgreSQL expression tree, explicit exclusion columns and the exclusion predicate. It recognizes presets from the stored definitions. The standard `.dbm` stores the physical constraints.

See [relationship-notation.md](relationship-notation.md) for the agreed monochrome notation, symbol placement and orientation.

### Manual layout

A dictionary or enum with only standard columns and a Descriptive link to its direct parent can be folded into that parent. Click the dictionary or enum symbol on the right of the catalog header. The parent displays the local module name and adds `.label` when the Descriptive link has a label. The FK nullability marker stays on the left. The catalog symbol and **L** sit at the right. Click the catalog symbol to open the catalog to the right of its parent. The editor routes the Descriptive line again with standard automatic routing. The folded state is saved as diagram layout. Standalone catalog boxes hide their standard fields when all are present. If some are omitted, the boxes show the standard fields that are present. Audit fields stay hidden.

Use **Delete** from a folded catalog row's context menu, as with a column. **Ctrl**+click selects several rows for deletion. Deleting the last folded Descriptive link removes the catalog and its language extension in the same undoable edit, provided any other dependencies have been removed. The edit removes their keys, indexes, owned sequences, grants and derived relationship lines. Deleting a Descriptive line from an expanded catalog keeps the table. When a structural change gives a folded catalog or language extension a new path, the editor updates its physical names according to the same naming rules.

Module titles align to the left. Choose **New → Language extension** from the module's context menu to create its `_l` table. Click **L** in the module footer or a folded catalog row to create or edit the extension. Use **Remove language extension** in that dialog to delete the table. Undo restores the table and its fields. Language extensions and their relationship lines stay off the diagram.

The register and namespace headers carry ledger and folder icons, respectively. Namespace-only modules display the folder icon by itself.

Drag any edge or corner to resize a table. The pointer shows the available direction when it reaches the resize area. The opposite edge stays in place, and the table retains enough space for its visible fields. Removing a column or constraint preserves the module's current size, including after saving and reopening. Adding either expands the table only when more space is needed. With object alignment enabled, placing or moving a table snaps its position. Resizing snaps the dragged edges where the minimum table size permits it.

Automatic routing avoids tables and looks for free anchors and paths alongside existing lines. It prefers a straight route with clearance. Orthogonal crossings remain possible. Drag the line to reroute it near the pointer. The router can change the table sides used by either anchor. Dragging one endpoint pins it at the chosen position. The other anchor can slide or change edges. When a table moves or changes size and a bent link cannot become straight, the router keeps both former anchors if a clear route is available. If only one anchor can be kept, it prefers the one on the stationary table. With object alignment enabled, automatically repositioned anchors snap along the available edge wherever there is a usable grid point. Hold **Shift** and drag to adjust one orthogonal segment. Double-click the line with **Ctrl** to restore automatic routing. **Alt** changes the table at the dragged endpoint.

Manual sizes, anchors and routes can be undone and redone. Saving records the visible Membership and FK routes, including automatic routes. Reopening restores their geometry while both endpoints are unchanged. Moving a table or requesting a reroute updates the affected routes. The DBM stores the extra layout in an XML comment without adding schema attributes or SQL objects. Standard pgModeler can open the model and may omit the extra layout when saving it.

## Application repository workflow
Keep current.dbm (approved model) and changes.dbm (working model). Start from identical files, edit changes graphically, compare semantically, create incremental migrations (currently Flyway), verify in development/test, then copy changes to current. Layout-only changes need no SQL. Keep migrations and approved model consistent in Git. Never overwrite pending changes or rewrite applied migrations. Review ambiguous renames and destructive operations. Periodically compare current with database metadata and report differences; corrections are explicitly approved and normally performed in the graphical editor. Automated XML rewriting is not required.
