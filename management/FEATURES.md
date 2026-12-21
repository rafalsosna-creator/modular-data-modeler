# Modular Data Modeler features

Initial documented baseline for the Modular Data Modeling editor. Future changes link to their accepted tasks at the affected feature entries.

## 1 Model authoring

### 1.1 Modules and namespace hierarchy

Create root and nested modules and preview the table and primary key names. The editor derives each module's identity and path from its physical definition and updates dependent names when a structural parent changes.

### 1.2 Relationships and diagram gestures

Create Module membership, Ownership, Descriptive and Reference links. The editor distinguishes namespace structure, diagram endpoints and physical foreign keys. A relationship drag to empty space can create a module and the relationship in one undoable edit.

### 1.3 Columns and table editing

Add or edit column names, data types and optionality. Native editors are available for advanced physical definitions. The editor also supports External tables and language extensions.

Business and dictionary modules support continuous effectivity with independently optional effective and last-expiry fields. The editor derives the associated constraints from the selected columns and structural Ownership. See [Standard App task 1.2.0-1](https://gitlab.com/ai-apps3782749/standard-app/-/blob/management/management/tasks/1.2.0-1.md).

## 2 Diagram verification and display

### 2.1 MDM verification

Verify diagram declarations, apply unambiguous repairs and report unresolved issues. The verification report shows the remaining problems and the changes applied to the model.

### 2.2 Layout and relationship notation

Render MDM relationship symbols and role labels, display constraint numbers, and maintain manually adjusted routes and diagram placement when saving the DBM.

## 3 Change register

### 3.1 Track and restore draft changes

Track table and column changes from the draft baseline. Review entries in the change register and restore supported deletions or revert changes with undo and redo.

### 3.2 Migration instructions and draft flags

Add instructions to tracked operations or create standalone instructions. Set table and column draft flags to defer work from the migration scope while retaining it in the working draft.

## 4 Migration Projection

### 4.1 Reset and Update

Use a verified Migration Projection to align the diagram with a migration baseline. Reset aligns declared objects and clears the change register. Update advances the baseline and carries forward applicable pending edits and migration instructions.

### 4.2 Diagram scope and reports

A verified level-zero model retains the product's root mnemonics before its first local table exists. Update preserves the draft at zero and advances it to the first real migration. See [Standard App task 1.2.0-2](https://gitlab.com/ai-apps3782749/standard-app/-/blob/management/management/tasks/1.2.0-2.md).

Use local root modules to select the comparison scope. Run operations in the editor or in batch and review the reported changes and unresolved findings.

## 5 Live model editing

### 5.1 Diagram sessions and CLI commands

Open or select a diagram with the CLI and work with the current in-memory model. The CLI reports duplicate open copies and guards edits with the session ID and revision. It previews and applies MDM edits, reads the change register, runs verification and repair, and supports layout, Undo, Redo and Migration Projection. CLI edits are saved only on explicit request. Module creation accepts optional diagram position and size. Diagram inspection reports the position and displayed size of each table in the open session. See [0.1.0-1](https://github.com/rafalsosna-creator/modular-data-modeler/blob/management/management/tasks/0.1.0-1.md), [0.1.0-3](https://github.com/rafalsosna-creator/modular-data-modeler/blob/management/management/tasks/0.1.0-3.md) and [0.1.0-4](https://github.com/rafalsosna-creator/modular-data-modeler/blob/management/management/tasks/0.1.0-4.md).

## 6 Product identity

### 6.1 Product version and updates

The editor and CLI display the MDM Modeler product identity and its independent version. Upstream application update checks are disabled. The DBM compatibility version remains independent of the displayed version. See [0.1.0-2](https://github.com/rafalsosna-creator/modular-data-modeler/blob/management/management/tasks/0.1.0-2.md).
