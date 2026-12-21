# Modular Data Modeler user guide

## Create a module

Select **New module**, choose the namespace and module kind, and enter the name and local mnemonic. Check the preview of the table and primary key names before confirming. To create a related module, choose the relationship kind and drag from the starting module to an empty area.

See [1.1 Modules and namespace hierarchy](FEATURES.md#11-modules-and-namespace-hierarchy) and [1.2 Relationships and diagram gestures](FEATURES.md#12-relationships-and-diagram-gestures).

## Verify and save a diagram

Open **Edit → MDM verification** to review applied changes and remaining problems. Use **Check again** after a correction. Save the diagram to persist the repairs.

See [2.1 MDM verification](FEATURES.md#21-mdm-verification).

## Record migration intent

Open **Change register** while working in `<model-name>.changes.dbm`. Double-click an entry to record a migration instruction. Use a standalone instruction for a data change that does not alter the schema. Mark a draft table or column when its implementation should be deferred.

See [3 Change register](FEATURES.md#3-change-register).

## Bring a working draft up to date

For a product without migrations, initialize the snapshot with the Standard App skill at [level zero](../docs/mdm/migration-projection.md#level-zero). Start the draft from that snapshot. Verify the saved roots, then design the first tables. An empty baseline field means the model still needs initialization.

Open **Edit → Migration Projection** and select the verified projection. Use **Update** for a working draft with pending edits. Use **Reset** for the informational snapshot when it should represent the verified schema. Review the report before saving.

See [4 Migration Projection](FEATURES.md#4-migration-projection).

## Edit an open diagram through the CLI

Each table returned by `diagram.inspect` has a `geometry` object with its diagram coordinates `x` and `y` and displayed `width` and `height`. The same values are available with `--table <schema.table>` and reflect edits in the open session.

Use the installed `pgmodeler-cli --mdm diagram.open --diagram <path>` to open or select the draft. Use `diagram.inspect` to read the open model and `diagram.verify` to report findings. For an edit, run its command with `--preview`, then apply with the returned `--if-session` and `--if-revision`. Use `diagram.save` with the current session ID and revision to write changes explicitly.

See [5.1 Diagram sessions and CLI commands](FEATURES.md#51-diagram-sessions-and-cli-commands).

Use `module.create --x 480 --y 160` to place a new module and `--width 320 --height 240` to size it. Supply both flags in each pair you use. Either pair can be omitted. The preview and apply responses report the resulting bounds in `data.geometry` when you supply geometry. Creation, placement, sizing and any requested relationship form one undoable edit.
