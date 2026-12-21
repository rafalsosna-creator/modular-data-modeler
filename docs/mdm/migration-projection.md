# Migration Projection in Modular Data Modeler

This guide specifies the approved target behavior for Reset and Update. See the [platform standard](../../../standard-app/platform/docs/data-model/MIGRATION_PROJECTION.md) for what the operations compare and how they rebase individual changes.

The `standard-app-update-diagram` skill builds or reuses a PostgreSQL database and records its source revision and executed Flyway levels. The [Migration Projection standard](../../../standard-app/platform/docs/data-model/MIGRATION_PROJECTION.md#source-and-scope) defines the database names. The skill leaves the database available after every operation. Database cleanup is manual. Modeler connects read-only and verifies both the projection metadata and actual migration history before using it.

## Diagram settings

The DBM XML stores the project ID and baseline migration number. Each local top-level namespace table (`_m`) in the model selects its branch in the same PostgreSQL schema. Reset and Update include the root table and its descendants. Diagram visibility has no effect on scope. Verify External references against the projection without editing their diagram definitions.

## Level zero

Before the first product migration, initialize a model with its project ID and planned root mnemonics. Run Reset against a verified [level-zero projection](../../../standard-app/platform/docs/data-model/MIGRATION_PROJECTION.md#level-zero-and-the-first-migration). Creating an empty file alone does not establish a baseline.

The projection records `000000000000` for the empty track and lists its mnemonics under `zeroRoots`, keyed by Flyway history name. Modeler requires real MAM and platform histories. It rejects a history or product objects for an empty track, or roots that disagree with the diagram. A successful Reset preserves the roots in the public schema without requiring an existing namespace table. Reopen this snapshot or a copy as a working draft. Both the dialog and batch operations can use its saved roots.

Update at zero preserves locally added tables and pending instructions. After V1 is verified, Reset the informational snapshot and Update the working draft against V1. Update rejects an unknown starting baseline and cannot move V1 back to zero.

## Update and the change register

Use Update when migrations from another source land while you are working in `<model-name>.changes.dbm`. Update replaces the draft's starting schema with the new projection and carries your pending edits forward. The editor uses the previous baseline and the draft to identify those edits. It takes untouched definitions from the projection and retains your target where an edit is still pending. The structural register then describes the difference from the new baseline to the rebased draft.

For example, a pending deletion is resolved when the projection already omits the table or column. A local column rename can become an addition if the original column disappeared from the projection and the target column is still needed in the draft. Preserve standalone migration instructions and surface linked instructions for review when their structural operation is resolved or changes kind. [Platform rebase rules](../../../standard-app/platform/docs/data-model/MIGRATION_PROJECTION.md#rebase-definitions-and-instructions)

Reset and Update apply the projection's column order in the diagram. Update places renamed columns in their baseline slots, skips pending deletions and appends draft-only columns in their existing relative order. When a draft addition is present in the projection, it takes its projected position. A reorder by itself creates no migration operation.

### Domains and translated CHECKs

Reset and Update include declared domains belonging to the selected roots. Identify each domain by its schema-qualified name and owning module, using the original name in the register for a pending rename. Apply domains before their dependents and remove them after reconciling dependent declarations. Reset aligns them with the projection. Update rebases domain additions, renames, edits and removals and reports its effects on their migration instructions. Verify declared external domains against the projection. MAM supplies and verifies the standard Platform domains, which are selectable in the add and edit column forms. [Platform domain comparison rules](../../../standard-app/platform/docs/data-model/MIGRATION_PROJECTION.md#match-domain-declarations)

Compare declared `_sc` and `_c` CHECKs at their source. Modeler MAM reconciles copies in language extensions after applying the declared changes. Projected copies and automatic text `_ac` constraints stay outside declaration comparison and the change register.

## Interactive workflow

Open **Edit → Migration Projection**. The project ID, baseline migration number and root mnemonics appear above the two tabs. For a new empty product use the initial batch Reset described above. For an existing model without saved roots, local top-level namespace modules supply the scope.

| Tab | Contents |
| --- | --- |
| Connection | Enter connection parameters or load a JSON connection file that fills the fields. Start **Reset** or **Update** here. |
| Last report | Show the operation type (**Reset** or **Update**), run date and time, connection information and the highest severity. Show individual findings in a scrollable report below. |

On opening the form, populate the fields with the diagram's saved last-used connection settings when present. Prompt for confirmation for both operations. Identify the projection and verified target level. For Reset, state that it replaces the project's declarations with the projected declarations and clears the change register. For Update, state that it advances the baseline and rebases pending edits and their instructions. Use Reset by default for `<model-name>.current.dbm` and Update by default for `<model-name>.changes.dbm`. Update uses the latest migration in the selected revision. An older projection level requires explicit selection for Reset.

The report lists added, removed and updated objects and explains each effect on the change register. It includes the previous and attempted migration levels. An `Info` entry describes a normal action or result. A `Warning` records a correction that needs attention, such as a rename canceled because its target now exists. An `Error` means a step could not be completed. Continuing past errors requires explicit confirmation. If the operation is accepted with unresolved errors, the baseline migration number stays at its previous value. New tables form an offset stack in the upper-left corner. Existing tables keep their placement.

The diagram, register, project metadata, last-used non-secret connection settings and last applied report stay in memory until the user saves the DBM. Closing without saving leaves the file as it was. A partial operation accepted with errors can be saved with its report and the previous baseline. Canceling an operation preserves the previous applied report in the diagram.

## Batch workflow

Create an empty DBM with the project ID and the root mnemonics for its first batch Reset. This command works offline and requires a new output path. Replace `<model-name>` with the name of the owning model, such as `reference`. The first applied Reset supplies the baseline migration number and populates the requested branches.

```console
pgmodeler-cli --create-mdm-model --project reference --roots std --output "database/model/<model-name>.current.dbm"
```

When Reset starts from a missing DBM, the `standard-app-update-diagram` skill uses this command to stage an empty model with the supplied project ID and roots. It saves the applied Reset to the requested diagram path by default.

Expose both operations through `pgmodeler-cli`. Take the diagram path, operation, projection connection and JSON report path. Support individual connection parameters and a JSON connection file. Pass authentication through the connection settings or the local PostgreSQL credential mechanism. Allow the caller to choose whether an operation with errors can apply the changes that succeeded. Apply the same metadata checks, matching, severity and baseline rules as in the dialog.

Pass `--migration-projection reset` or `--migration-projection update`, `--input` and `--report`. Use `--output` to save the applied DBM. Provide `--connection-info` or direct `--host`, `--port`, `--database`, `--user` and SSL parameters. Use `--project` to identify a diagram without a project ID. Use `--roots std,agn` to include additional branches whose top-level namespace tables exist in the projection. Batch Reset of a newly initialized empty diagram can use the mnemonics supplied at creation. `--continue-on-error` permits saving a partial result with the previous baseline. Use a protected pgpass file or `PGPASSWORD` in batch.

The batch report is a JSON file that the skill can read after the Modeler exits, including when a validation or synchronization error prevents saving the diagram. It identifies the operation, connection, migration levels, overall severity, object changes and register changes. Batch persistence goes through the same save semantics as the editor. Save the diagram only when the operation is applied and the caller requests persistence. Keep credentials outside the saved DBM and reports. The DBM remains XML, with its saved report stored as JSON data.

When reviewing an automated run, use the JSON report and the resulting DBM together. An unresolved error can leave the baseline at its previous number even when some changes were saved. Retry with the same projection after fixing the reported problem.
