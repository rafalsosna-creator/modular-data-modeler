# Modular Data Modeling

Define semantics. Derive technical details.

## Scope
Modular Data Modeler is a derivative of pgModeler Community, initially based on v2.0.1. Preserve the PostgreSQL physical model and standard DBM format. Adapt the authoring experience to the methodology, not the database engine.

## Modules
Use Module instead of Classeton in the new methodology. Modules form a hierarchical namespace. Each has a three-character mnemonic (alphanumeric, first character not numeric), a name, and a path formed by concatenating ancestor mnemonics. The full mnemonic is path + local mnemonic. Preserve existing hierarchical naming conventions.

A table name consists of the path, separator underscore (when applicable), module name, and applicable purpose suffix. Internal underscores in module names are not additional namespace levels. The primary key is the full mnemonic followed by an underscore (e.g. cus_, per_, cusatr_).

| Suffix | Purpose |
| --- | --- |
| _m | Namespace-only module; empty table with only PK carrying the mnemonic |
| _e | Enum |
| _d | Dictionary |
| _r | Registry/log |
| none | Proposed convention for ordinary business entities; confirm before enforcement |

The legacy _s designation for static namespace modules is intended to be replaced by _m. Do not silently rename existing database objects.

## Relationships
A reference FK derives its name from the referenced PK, with an optional role suffix. Ownership adds one additional underscore before the role. Examples: cus_, cus__, usr_created, usr_changed, per__responsible. Ownership defaults to mandatory, may be optional, and always uses ON DELETE CASCADE. Mandatory maps to NOT NULL. Defaults for ordinary references (mandatory and delete action) remain to be confirmed.

Relationship authoring should require only endpoints, ownership, mandatory and optional role in the common case. Generate technical names and constraints automatically. Do not conflate ownership with identifying relationships or infer it solely from CASCADE.

## Diagram notation
Hide PK and FK columns independently; also provide optional filtering of technical columns and data types. Preserve all physical definitions. Display only the role suffix as the relationship label; no label if no role. Use orthogonal routing, manual route adjustment and persisted positions/routes.

Custom relationship notation: at the referencing endpoint, an open crow's foot represents a reference, a filled triangular foot represents ownership, and an adjacent open circle indicates nullable FK. No circle means mandatory. This is intentionally not standard Crow's Foot cardinality notation. Preserve ordinary notation as an option. Exact glyph geometry should be reviewed against user sketches before final implementation.

Namespace-only modules display a header rather than empty attribute sections. Module type styling may be derived from table suffix; palette is not finalized.

## Application repository workflow
Keep current.dbm (approved model) and changes.dbm (working model). Start from identical files, edit changes graphically, compare semantically, create incremental migrations (currently Flyway), verify in development/test, then copy changes to current. Layout-only changes need no SQL. Keep migrations and approved model consistent in Git. Never overwrite pending changes or rewrite applied migrations. Review ambiguous renames and destructive operations. Periodically compare current with database metadata and report differences; corrections are explicitly approved and normally performed in the graphical editor. Automated XML rewriting is not required.
