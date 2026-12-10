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
| none | Proposed convention for ordinary business entities; confirm before enforcement |

The legacy _s designation for static namespace modules is intended to be replaced by _m. Do not silently rename existing database objects.

## Relationships: semantics and physical representation

| Kind | Meaning | FK placement | Structural by default |
| --- | --- | --- | --- |
| Ownership | A dependent artifact belongs to its owner | Owned module references owner | Yes |
| Descriptive | Direct namespace child dictionary/enum describes a property, classification or status of its parent artifact | Described artifact references dictionary/enum | Always |
| Reference | Association between otherwise independent modules | Referencing module references target | No |
| Module membership | Direct namespace membership; not a physical database relationship | No FK | Always |

A reference or descriptive FK derives its name from the referenced PK, with an optional role suffix. Ownership adds one additional underscore before the role. Examples: cus_, cus__, usr_created, usr_changed, per__responsible. Ownership defaults to mandatory, may be optional, and always uses ON DELETE CASCADE. Mandatory maps to NOT NULL for every physical relationship. Defaults for ordinary references and descriptive relationships remain to be confirmed. Do not conflate ownership with identifying relationships or infer it solely from CASCADE.

Classify ownership from the FK naming convention (additional underscore immediately after the referenced mnemonic separator), descriptive from a non-ownership FK targeting a dictionary or enum whose path equals the referencing artifact's full mnemonic, and reference otherwise (including references to dictionaries/enums outside that immediate path). Ownership takes precedence. Do not treat arbitrary double underscores elsewhere as ownership.

## Structural relationships and path
The structural hierarchy is a directed forest embedded in the model's relationship graph. Ownership and Descriptive are carriers of structure; Reference is purely associative. A direct module membership edge also carries structure, without a physical FK.

- Ownership: the owned module is normally a direct namespace child of its owner.
- Descriptive: the dictionary or enum is always a direct namespace child of the described artifact. This structural direction is the reverse of the physical FK direction. An outline triangle at the FK-containing artifact boundary alone identifies the relationship and its structural direction. No square or path-exception stroke is used. A relationship to a dictionary or enum outside this immediate path is Reference. Within-path Ownership likewise needs no additional square.
- Module membership: a direct namespace child belongs to a parent module; use a line with an open square at the direct child boundary for explicit namespace grouping involving namespace-only modules.
- Reference: no namespace restriction and no path exception marker.

For a structural parent P and child C, C.path must equal P.fullMnemonic, not merely start with it. An ownership relationship outside this immediate path remains Ownership but is nonstructural; it is marked by a transverse stroke (Outside path / path exception). Descriptive has no outside-path variant: non-ownership links to dictionaries/enums outside the immediate path are Reference. An ownership FK outside the path still cascades on delete. Mandatory is independent of path membership.

A non-root module has exactly one structural parent; roots have none. Structural cycles are forbidden. Multiple semantic relationships, including multiple owners or consumers of a dictionary, are allowed, but must not introduce competing structural parents. Parallel relationships do not create additional namespace parents merely because they share endpoints. Validate ambiguity rather than inventing a parent. Moving a module to a different structural parent changes its path and the paths of its descendants, with corresponding naming changes; review physical renames and dependencies.

The intended authoring workflow derives the namespace from structural relationships and membership, while an existing model can be inspected in reverse by reading its names and PKs. An Ownership path exception is a deliberate design choice during authoring; a renderer can derive the marker from actual path mismatch. Do not silently accept accidental path mismatches as intentional exceptions in validation. Determine how to retain explicit exception intent without compromising DBM compatibility.

## Namespace-only modules and graphical indirection
A namespace-only (_m) module may be nested below another module, including a data-bearing module, or act as a root namespace. Its only physical column is its PK; no business records are required. Show direct membership as a line terminating in an open square at the child module boundary, not as a fabricated FK or constraint. Derive membership from the namespace path.

A namespace-only module can serve as the graphical referenced endpoint of a physical relationship, never as the FK-containing endpoint. Resolve the physical referenced table by walking upward through the namespace-only ancestors to the nearest non-_m module. If no such ancestor exists, reject the physical relationship rather than inventing a target. Generate the FK name, nullability and constraints against that actual data-bearing target. No FK may point to a namespace-only table merely to implement a visual connection.

For example, customer (cus) contains cus_attribute_m (cusatr). An owned value module under cus_attribute_m can be graphically connected to that namespace module, but its physical ownership FK is cus__ referencing customer.cus_. The graphical structural parent determines the direct path; the resolved physical parent determines the SQL reference. Apply the same separation of graphical endpoint and physical endpoint when evaluating path rules for relationships involving namespace indirection, and explicitly verify descriptive cases where structural and FK directions differ.

Graphical endpoint choice is not always recoverable uniquely from the physical FK alone. Investigate deterministic inference from path where sufficient, and compatible persistence of graphical endpoint selection and routing where necessary. Never add fake database relationships to carry layout metadata. Retain the ability of standard pgModeler to open and correctly interpret the physical model; document any presentation differences.

## Authoring
Create modules using name, mnemonic, parent/path and purpose, with generated table and PK names. Choose the relationship kind before connecting endpoints. For physical relationships, capture whether the FK is mandatory and an optional role. Ownership also supports an explicit outside-path choice. Descriptive always establishes immediate namespace parentage. Use Reference for an external dictionary or enum. Membership has no FK options. Derive technical names and constraints automatically. Retain advanced native editors. Ownership defaults to mandatory and its delete action is always CASCADE.

### Create a module by dragging a relationship

Choose the relationship kind directly from the diagram toolbar icons and drag from an existing module to an empty point on the diagram. On release, open the new module form with the relationship kind and starting module already selected. Show the proposed table and PK names as the user enters the module name, local mnemonic and purpose. Place the new module at the drop point when the user confirms.

For Module membership, Descriptive and within-path Ownership, the starting module is the structural parent. Set the new module's path to the parent's full mnemonic. For example, dragging from `cus_attribute_m` with full mnemonic `cusatr` gives the new module the path `cusatr`. Reference and an explicit outside-path Ownership allow the user to select the new module's namespace independently.

| Kind | FK for this gesture |
| --- | --- |
| Module membership | No FK |
| Ownership | The new module contains the FK. It references the starting module or its resolved data-bearing ancestor if the start is `_m`. |
| Descriptive | The starting module contains the FK. It references the new dictionary or enum module. |
| Reference | The starting module contains the FK. It references the new target as allowed by the physical endpoint rules. |

Confirmation creates both the new module and the relationship as one undoable edit. Canceling the form discards the preview. When either part fails validation, keep the form available for correction and leave the model as it was before the drag.

### Create a standalone module

Choose **New module** on the diagram toolbar. Enter the module name and local mnemonic, choose the purpose and the primary key type, then select a root or a direct namespace parent in the schema. A qualifying direct parent is a namespace-only module or a data-bearing module for which the new child is namespace-only. The form previews the generated table name and PK column before it creates them. Use a structural relationship when creating a data-bearing child of a data-bearing module.

## Diagram notation
Hide PK and FK columns independently; also provide optional filtering of technical columns and data types. Preserve all physical definitions. Display only the role suffix as the relationship label; no label if no role. Use orthogonal routing, manual route adjustment and persisted positions/routes. Namespace-only modules display a header rather than empty attribute sections. Module type styling may be derived from table suffix; palette is not finalized.

See [relationship-notation.md](relationship-notation.md) for the agreed monochrome notation, symbol placement and orientation.

## Application repository workflow
Keep current.dbm (approved model) and changes.dbm (working model). Start from identical files, edit changes graphically, compare semantically, create incremental migrations (currently Flyway), verify in development/test, then copy changes to current. Layout-only changes need no SQL. Keep migrations and approved model consistent in Git. Never overwrite pending changes or rewrite applied migrations. Review ambiguous renames and destructive operations. Periodically compare current with database metadata and report differences; corrections are explicitly approved and normally performed in the graphical editor. Automated XML rewriting is not required.
