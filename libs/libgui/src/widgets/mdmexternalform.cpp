/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#include "mdmexternalform.h"
#include "databasemodel.h"
#include "globalattributes.h"
#include "modelwidget.h"
#include "objectsscene.h"
#include "operationlist.h"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QSettings>
#include <QTabWidget>
#include <QTreeWidget>
#include <algorithm>
#include <memory>

namespace
{
QString tr(const char *text)
{
	return QCoreApplication::translate("MdmExternalForm", text);
}

const QString HistoryKey = QStringLiteral("mdm/external-source-history");
const QRegularExpression NamePattern(QStringLiteral(R"(\A[a-z][A-Za-z0-9]*\z)"));
const QRegularExpression MnemonicPattern(QStringLiteral(R"(\A[a-z][a-z0-9]{2}\z)"));
const QRegularExpression PathPattern(QStringLiteral(R"(\A(?:[a-z][a-z0-9]{2})*\z)"));
const QRegularExpression KeyPattern(QStringLiteral(R"(\A((?:[a-z][a-z0-9]{2})*)([a-z][a-z0-9]{2})_\z)"));
const QRegularExpression TablePattern(QStringLiteral(R"(\A((?:[a-z][a-z0-9]{2})+_)?([a-z][A-Za-z0-9]*)\z)"));
const QRegularExpression SuffixPattern(QStringLiteral(R"(_[derm]\z)"));

Mdm::TableKind tableKind(const QString &suffix)
{
	using Mdm::TableKind;
	if(suffix == "_d")
		return TableKind::Dictionary;
	if(suffix == "_e")
		return TableKind::Enum;
	if(suffix == "_r")
		return TableKind::Register;
	return suffix == "_m" ? TableKind::Namespace : TableKind::Business;
}

struct SourceTable
{
	Table *table;
	Mdm::ExternalIdentity identity;
	Column *key = nullptr;
	QString error;
};

SourceTable describeSource(Table *table)
{
	SourceTable row {table, {}};
	const auto physical_name = table->getName();
	const auto suffix = SuffixPattern.match(physical_name).captured();
	const auto name_match = TablePattern.match(physical_name.chopped(suffix.size()));
	auto *primary = table->getPrimaryKey();
	if(primary && primary->getColumnCount(Constraint::SourceCols) == 1)
		row.key = primary->getColumn(0, Constraint::SourceCols);
	const auto key_match = KeyPattern.match(row.key ? row.key->getName() : QString());
	auto named_path = name_match.captured(1);
	if(!named_path.isEmpty())
		named_path.chop(1);
	row.identity = {key_match.hasMatch() ? key_match.captured(1) : named_path,
					name_match.captured(2), key_match.captured(2), tableKind(suffix)};

	if(!name_match.hasMatch())
		row.error = tr("The physical name must use a complete mnemonic path, a camelCase name and a supported table suffix.");
	else if(!row.key)
		row.error = tr("The table must declare a single-column primary key.");
	else if(table->getColumn(0) != row.key)
		row.error = tr("The declared primary key must be the first column.");
	else if(!key_match.hasMatch())
		row.error = tr("The primary key name must contain a complete path and a three-character mnemonic followed by an underscore.");
	else if(named_path != row.identity.path)
		row.error = tr("The path in the physical name differs from the primary key path.");
	else if(!row.key->getType().isExactTo(PgSqlType(Mdm::primaryKeyType(row.identity.kind))))
		row.error = tr("The primary key type must be %1.").arg(Mdm::primaryKeyType(row.identity.kind));
	else if(row.identity.kind == Mdm::TableKind::Namespace)
		row.error = tr("Namespace tables cannot be imported.");
	return row;
}

QString absoluteSource(const QString &filename)
{
	const QFileInfo file(filename);
	const auto canonical = file.canonicalFilePath();
	return canonical.isEmpty() ? QDir::cleanPath(file.absoluteFilePath()) : canonical;
}

QString importStatus(DatabaseModel *model, const SourceTable &row, const QString &source, Schema *destination = nullptr)
{
	const auto source_signature = row.table->getSignature();
	const auto signature = destination ? destination->getName(true) + '.' + row.table->getName(true) : source_signature;
	if(auto *existing = model->getObject(signature, {ObjectType::Table, ObjectType::View, ObjectType::ForeignTable, ObjectType::Sequence}))
	{
		if(Mdm::isExternal(existing))
		{
			const auto &link = *static_cast<Table *>(existing)->getDiagramLayout().external_table;
			if(link.source_table == source_signature && absoluteSource(link.source_file) == source)
				return tr("Imported");
		}
		return tr("Conflict. This qualified name is already in use.");
	}
	return row.error;
}

void populateSources(QTreeWidget &tree, DatabaseModel *model, DatabaseModel *source_model, const QString &filename)
{
	tree.clear();
	std::vector<SourceTable> rows;
	for(auto *object : *source_model->getObjectList(ObjectType::Table))
	{
		auto *table = static_cast<Table *>(object);
		if(!Mdm::isLanguageExtension(table))
			rows.push_back(describeSource(table));
	}
	std::sort(rows.begin(), rows.end(), [](const SourceTable &left, const SourceTable &right) {
		const auto lhs = left.identity.name.isEmpty() ? left.table->getName() : left.identity.name;
		const auto rhs = right.identity.name.isEmpty() ? right.table->getName() : right.identity.name;
		const auto order = QString::compare(lhs, rhs, Qt::CaseSensitive);
		return order == 0 ? left.table->getSignature() < right.table->getSignature() : order < 0;
	});
	QHash<const BaseObject *, QHash<QString, const SourceTable *>> parents;
	for(const auto &row : rows)
	{
		if(row.identity.mnemonic.isEmpty())
			continue;
		auto &index = parents[row.table->getSchema()];
		const auto full = row.identity.path + row.identity.mnemonic;
		index[full] = index.contains(full) ? nullptr : &row;
	}
	QHash<const SourceTable *, QList<const SourceTable *>> children;
	for(const auto &row : rows)
		children[parents.value(row.table->getSchema()).value(row.identity.path)].append(&row);
	const auto add_row = [&](const auto &add, const SourceTable &row, QTreeWidgetItem *parent) -> void {
		auto *item = parent ? new QTreeWidgetItem(parent) : new QTreeWidgetItem(&tree);
		item->setText(0, QStringLiteral("%1 [%2]").arg(row.table->getName(),
								row.identity.mnemonic.isEmpty() ? QStringLiteral("?") : row.identity.mnemonic));
		item->setText(1, row.table->getSchema()->getName());
		const auto status = importStatus(model, row, filename);
		item->setText(2, status);
		item->setToolTip(2, status);
		item->setData(0, Qt::UserRole, row.table->getSignature());
		if(!status.isEmpty())
			item->setFlags(item->flags() & ~Qt::ItemIsSelectable);
		for(auto *child : children.value(&row))
			add(add, *child, item);
	};
	for(auto *root : children.value(nullptr))
		add_row(add_row, *root, nullptr);
	tree.expandAll();
	tree.resizeColumnToContents(0);
	tree.resizeColumnToContents(1);
}

QString createExternal(DatabaseModel *model, OperationList *operations, Schema *schema,
					   const Mdm::ExternalIdentity &identity, const QString &description, const QString &key_description,
					   const QPointF &position, int scene_index, const SourceTable *source, const QString &source_file)
{
	auto error = identity.error();
	if(!error.isEmpty())
		return error;
	std::unique_ptr<Schema> schema_container;
	if(!schema && source)
	{
		// The native DBM needs the matching schema to resolve the qualified name.
		schema_container = std::make_unique<Schema>();
		schema_container->setName(source->table->getSchema()->getName());
		schema_container->setSQLDisabled(true);
		schema = schema_container.get();
	}
	if(!schema || schema->isProtected())
		return tr("Choose an editable schema.");
	const auto signature = schema->getName(true) + '.' + BaseObject::formatName(identity.tableName());
	if(model->getObject(signature, {ObjectType::Table, ObjectType::View, ObjectType::ForeignTable, ObjectType::Sequence}))
		return tr("The qualified name %1 is already in use.").arg(signature);
	bool ambiguous = false;
	if(Mdm::findModule(model, schema, identity.path + identity.mnemonic, &ambiguous) || ambiguous)
		return tr("The full mnemonic %1 is already in use in this schema.").arg(identity.path + identity.mnemonic);
	if(Mdm::findModuleByName(model, schema, identity.path, identity.name))
		return tr("This module name is already in use in this namespace.");
	if(Mdm::relationNameExists(model, schema, identity.keyName()))
		return tr("The primary key name %1 is already in use in this schema.").arg(identity.keyName());

	auto table = std::make_unique<Table>();
	auto key = std::make_unique<Column>();
	auto primary = std::make_unique<Constraint>();
	table->setName(identity.tableName());
	table->setSchema(schema);
	table->setPosition(ObjectsScene::isAlignObjectsToGrid() ? ObjectsScene::alignPointToGrid(position) : position);
	table->setSceneIndex(scene_index);
	// Upstream pgModeler understands this flag even when it ignores the diagram comment.
	table->setSQLDisabled(true);
	auto layout = table->getDiagramLayout();
	layout.external_table = source ? ExternalTable{source_file, source->table->getSignature()} : ExternalTable{};
	table->setDiagramLayout(layout);
	table->setDiagramDescription(source ? source->table->getDiagramDescription() : description);
	key->setName(identity.keyName());
	key->setType(PgSqlType(Mdm::primaryKeyType(identity.kind)));
	key->setNotNull(true);
	key->setDiagramDescription(source ? source->key->getDiagramDescription() : key_description);
	if(source)
	{
		auto *original = source->key;
		key->setType(original->getType());
		key->setDefaultValue(original->getDefaultValue());
		if(auto *sequence = original->getSequence())
			key->setDefaultValue(QStringLiteral("nextval('%1'::regclass)").arg(sequence->getSignature().replace("'", "''")));
		if(original->isIdentity())
		{
			key->setIdentityType(original->getIdentityType());
			key->setIdSeqAttributes(original->getIdSeqMinValue(), original->getIdSeqMaxValue(),
									original->getIdSeqIncrement(), original->getIdSeqStart(), original->getIdSeqCache(), original->isIdSeqCycle());
		}
		else if(original->isGenerated())
			key->setGenerated(true);
	}
	primary->setConstraintType(ConstraintType::PrimaryKey);
	primary->setName(identity.keyName());
	table->addColumn(key.get());
	primary->addColumn(key.release(), Constraint::SourceCols);
	table->addConstraint(primary.get());
	primary.release();

	if(schema_container)
		model->addSchema(schema);
	try
	{
		model->addTable(table.get());
	}
	catch(...)
	{
		if(model->getTable(signature) == table.get())
			model->removeTable(table.get());
		if(schema_container)
			model->removeSchema(schema);
		throw;
	}
	const bool created_schema = bool(schema_container);
	if(created_schema)
	{
		operations->startOperationChain();
		operations->registerObject(schema_container.release(), Operation::ObjCreated);
	}
	operations->registerObject(table.release(), Operation::ObjCreated);
	if(created_schema)
		operations->finishOperationChain();
	return {};
}
}

QString Mdm::ExternalIdentity::tableName() const
{
	return (path.isEmpty() ? QString() : path + '_') + name + tableSuffix(kind);
}

QString Mdm::ExternalIdentity::keyName() const
{
	return path + mnemonic + '_';
}

QString Mdm::ExternalIdentity::error() const
{
	if(!NamePattern.match(name).hasMatch())
		return tr("Use a local camelCase name starting with a lowercase letter.");
	if(!MnemonicPattern.match(mnemonic).hasMatch())
		return tr("Enter a three-character lowercase mnemonic beginning with a letter.");
	if(!PathPattern.match(path).hasMatch())
		return tr("Enter an empty path or a sequence of complete lowercase mnemonics.");
	if(kind < TableKind::Business || kind > TableKind::Register)
		return tr("Choose Business, Dictionary, Enum or Register.");
	if(tableName().size() > BaseObject::ObjectNameMaxLength || keyName().size() > BaseObject::ObjectNameMaxLength)
		return tr("The physical table or primary key name exceeds PostgreSQL's identifier length.");
	return {};
}

std::optional<Mdm::ExternalIdentity> Mdm::editableExternalIdentity(Table *table)
{
	if(!isExternal(table))
		return {};
	const auto row = describeSource(table);
	return row.error.isEmpty() ? std::optional<ExternalIdentity>{row.identity} : std::nullopt;
}

std::unique_ptr<DatabaseModel> Mdm::loadExternalSource(const QString &file, QString &absolute_file)
{
	if(file.isEmpty() || !file.endsWith(".dbm", Qt::CaseInsensitive) || !QFileInfo(file).isFile())
		return nullptr;
	auto source = std::make_unique<DatabaseModel>();
	absolute_file = absoluteSource(file);
	source->createSystemObjects(false);
	source->loadModel(absolute_file);
	return source;
}

QString Mdm::createExternalTable(DatabaseModel *model, OperationList *operations, Schema *schema,
								 const ExternalIdentity &identity, const QString &description, const QString &key_description,
								 const QPointF &position, int scene_index)
{
	if(model->isProtected())
		return tr("The model is protected.");
	return createExternal(model, operations, schema, identity, description, key_description, position, scene_index, nullptr, {});
}

QString Mdm::importExternalTable(DatabaseModel *model, OperationList *operations, Schema *schema, Table *source,
								 const QString &source_file, const QPointF &position, int scene_index)
{
	if(model->isProtected())
		return tr("The model is protected.");
	const auto row = describeSource(source);
	if(const auto error = importStatus(model, row, source_file, schema); !error.isEmpty())
		return error;
	return createExternal(model, operations, schema, row.identity, {}, {}, position, scene_index, &row, source_file);
}

bool Mdm::externalTableForm(ModelWidget *parent, DatabaseModel *model, OperationList *operations,
							BaseObject *initial_schema, const QPointF &position, int scene_index, Table *table)
{
	if(model->isProtected() || (table && (table->isProtected() || table->getSchema()->isProtected())))
		return false;
	QDialog form(parent);
	form.setObjectName(QStringLiteral("mdm_external_form"));
	form.setWindowTitle(table ? tr("Edit External table") : tr("New External table"));
	QVBoxLayout layout(&form);
	QTabWidget tabs;
	layout.addWidget(&tabs);

	QWidget manual;
	QFormLayout fields(&manual);
	QComboBox schemas, type;
	QLineEdit path, name, mnemonic;
	QPlainTextEdit description, key_description;
	path.setObjectName(QStringLiteral("mdm_external_path"));
	name.setObjectName(QStringLiteral("mdm_external_name"));
	mnemonic.setObjectName(QStringLiteral("mdm_external_mnemonic"));
	type.setObjectName(QStringLiteral("mdm_external_type"));
	description.setObjectName(QStringLiteral("mdm_table_description"));
	key_description.setObjectName(QStringLiteral("mdm_column_description"));
	description.setMaximumHeight(76);
	key_description.setMaximumHeight(76);
	type.addItems({tr("Business"), tr("Dictionary (_d)"), tr("Enum (_e)"), tr("Register (_r)")});
	for(auto *schema : *model->getObjectList(ObjectType::Schema))
		if(!schema->isProtected() && (!schema->isSystemObject() || schema->getName() == "public"))
			schemas.addItem(schema->getName());
	if(initial_schema)
		schemas.setCurrentText(initial_schema->getName());
	if(table)
	{
		const auto existing = editableExternalIdentity(table);
		if(!existing)
			return false;
		path.setText(existing->path);
		name.setText(existing->name);
		mnemonic.setText(existing->mnemonic);
		type.setCurrentIndex(static_cast<int>(existing->kind));
		description.setPlainText(table->getDiagramDescription());
		key_description.setPlainText(table->getColumn(0)->getDiagramDescription());
	}
	else
		fields.addRow(tr("Schema"), &schemas);
	fields.addRow(tr("Path"), &path);
	fields.addRow(tr("Name"), &name);
	fields.addRow(tr("Mnemonic"), &mnemonic);
	fields.addRow(tr("Type"), &type);
	fields.addRow(tr("Description"), &description);
	fields.addRow(tr("Primary key description"), &key_description);
	QLabel preview;
	preview.setTextFormat(Qt::PlainText);
	fields.addRow(tr("Physical definition"), &preview);
	const auto saved_source = table ? *table->getDiagramLayout().external_table : ExternalTable{};
	const auto local_filename = parent->getFilename();
	const auto local_dir = QFileInfo(local_filename).absoluteDir();
	const auto display_path = [&](const QString &filename) {
		return QDir::toNativeSeparators(local_filename.isEmpty() ? filename : local_dir.relativeFilePath(filename));
	};
	QLineEdit source_path;
	QPushButton browse_link(tr("Browse…")), open_link(tr("Open"));
	QHBoxLayout source_link;
	const auto saved_path = saved_source.source_file.isEmpty() ? QString() : display_path(saved_source.source_file);
	if(table)
	{
		source_path.setObjectName(QStringLiteral("mdm_external_link_file"));
		source_path.setText(saved_path);
		source_path.setClearButtonEnabled(true);
		source_path.setPlaceholderText(tr("No source link"));
		source_path.setToolTip(tr("Enter an absolute path or a path relative to the local diagram. Clear the path to remove the source link."));
		open_link.setObjectName(QStringLiteral("mdm_external_open_link"));
		open_link.setEnabled(!saved_path.isEmpty());
		open_link.setToolTip(tr("Open the saved source diagram"));
		browse_link.setAutoDefault(false);
		open_link.setAutoDefault(false);
		source_link.addWidget(&source_path, 1);
		source_link.addWidget(&browse_link);
		source_link.addWidget(&open_link);
		fields.addRow(tr("Source DBM"), &source_link);
	}
	tabs.addTab(&manual, table ? tr("Definition") : tr("Manual"));

	QWidget importing;
	QFormLayout sources(&importing);
	QSettings settings(GlobalAttributes::getPath(GlobalAttributes::getConfigurationsPath(), "mdm-external.ini"), QSettings::IniFormat);
	QComboBox history;
	history.setObjectName(QStringLiteral("mdm_external_source_file"));
	history.setEditable(true);
	history.setInsertPolicy(QComboBox::NoInsert);
	history.addItems(settings.value(HistoryKey).toStringList());
	history.setCurrentIndex(-1);
	QPushButton browse(tr("Browse…")), read(tr("Read source"));
	read.setObjectName(QStringLiteral("mdm_external_read_source"));
	QHBoxLayout source_picker;
	source_picker.addWidget(&history, 1);
	source_picker.addWidget(&browse);
	source_picker.addWidget(&read);
	sources.addRow(tr("Source DBM"), &source_picker);
	QTreeWidget tree;
	tree.setObjectName(QStringLiteral("mdm_external_sources"));
	tree.setHeaderLabels({tr("Table"), tr("Schema"), tr("Status")});
	sources.addRow(&tree);
	if(!table)
		tabs.addTab(&importing, tr("Import from DBM"));

	QLabel error;
	error.setTextFormat(Qt::PlainText);
	error.setWordWrap(true);
	layout.addWidget(&error);
	QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
	layout.addWidget(&buttons);
	const auto identity = [&]() {
		return ExternalIdentity{path.text(), name.text(), mnemonic.text(), static_cast<TableKind>(type.currentIndex())};
	};
	const auto update_preview = [&]() {
		const auto current = identity();
		preview.setText(current.error().isEmpty() ?
						QStringLiteral("%1  ·  %2 %3").arg(current.tableName(), current.keyName(), primaryKeyType(current.kind)) : QString());
	};
	for(auto *field : {&path, &name, &mnemonic})
		QObject::connect(field, &QLineEdit::textChanged, &form, update_preview);
	QObject::connect(&type, &QComboBox::currentIndexChanged, &form, update_preview);
	update_preview();
	bool open_requested = false;
	QObject::connect(&browse_link, &QPushButton::clicked, &form, [&]() {
		const auto entered = QDir::fromNativeSeparators(source_path.text());
		const auto start = local_filename.isEmpty() ? entered : local_dir.absoluteFilePath(entered);
		const auto file = QFileDialog::getOpenFileName(&form, tr("External table source"), start, tr("Database models (*.dbm)"));
		if(!file.isEmpty())
			source_path.setText(display_path(file));
	});
	QObject::connect(&source_path, &QLineEdit::textChanged, &form, [&](const QString &entered) {
		open_link.setEnabled(!saved_path.isEmpty() && entered == saved_path);
	});
	QObject::connect(&open_link, &QPushButton::clicked, &form, [&]() {
		const auto current = identity();
		auto *key = table->getColumn(0);
		if((current.tableName() != table->getName() || current.keyName() != key->getName() ||
				description.toPlainText() != table->getDiagramDescription() || key_description.toPlainText() != key->getDiagramDescription()) &&
				QMessageBox::question(&form, tr("Open source diagram"), tr("Discard the changes and open the source diagram?"),
									  QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Discard)
			return;
		open_requested = true;
		form.reject();
	});

	std::unique_ptr<DatabaseModel> source_model;
	QString source_filename;
	const auto read_source = [&](const QString &file) {
		error.clear();
		tree.clear();
		source_model.reset();
		try
		{
			QString filename;
			source_model = loadExternalSource(file, filename);
			if(!source_model)
			{
				error.setText(tr("Choose an existing .dbm file."));
				return;
			}
			source_filename = filename;
			auto recent = settings.value(HistoryKey).toStringList();
			recent.removeAll(filename);
			recent.prepend(filename);
			while(recent.size() > 12)
				recent.removeLast();
			settings.setValue(HistoryKey, recent);
			settings.sync();
			const QSignalBlocker block_history(&history);
			history.clear();
			history.addItems(recent);
			history.setCurrentIndex(0);
			populateSources(tree, model, source_model.get(), filename);
		}
		catch(Exception &failure)
		{
			error.setText(failure.getErrorMessage());
		}
	};
	QObject::connect(&read, &QPushButton::clicked, &form, [&]() { read_source(history.currentText()); });
	QObject::connect(&history, &QComboBox::textActivated, &form, read_source);
	QObject::connect(&history, &QComboBox::editTextChanged, &form, [&]() {
		if(source_model && QDir::cleanPath(history.currentText()) != source_filename)
		{
			source_model.reset();
			source_filename.clear();
			tree.clear();
		}
	});
	QObject::connect(&browse, &QPushButton::clicked, &form, [&]() {
		const auto file = QFileDialog::getOpenFileName(&form, tr("External table source"), history.currentText(), tr("Database models (*.dbm)"));
		if(!file.isEmpty())
			read_source(file);
	});
	QObject::connect(&tabs, &QTabWidget::currentChanged, &form, [&]() { error.clear(); });
	QObject::connect(&buttons, &QDialogButtonBox::rejected, &form, &QDialog::reject);
	bool changed = false;
	QObject::connect(&buttons, &QDialogButtonBox::accepted, &form, [&]() {
		try
		{
			QString failure;
			if(tabs.currentWidget() == &importing)
			{
				const auto selection = tree.selectedItems();
				auto *picked = source_model && !selection.isEmpty() ?
					source_model->getTable(selection.front()->data(0, Qt::UserRole).toString()) : nullptr;
				if(!picked)
				{
					error.setText(tr("Select a table available for import."));
					return;
				}
				failure = importExternalTable(model, operations, model->getSchema(picked->getSchema()->getName()),
											  picked, source_filename, position, scene_index);
			}
			else if(table)
			{
				std::optional<QString> source_file;
				const auto entered = QDir::fromNativeSeparators(source_path.text());
				if(entered != QDir::fromNativeSeparators(saved_path))
				{
					if(entered.isEmpty())
						source_file = QString();
					else if(!entered.endsWith(".dbm", Qt::CaseInsensitive))
					{
						error.setText(tr("Enter the path to a .dbm file."));
						return;
					}
					else if(local_filename.isEmpty() && QDir::isRelativePath(entered))
					{
						error.setText(tr("Save the local diagram before entering a relative source path, or use an absolute path."));
						return;
					}
					else
					{
						const auto filename = absoluteSource(local_dir.absoluteFilePath(entered));
						if(filename != saved_source.source_file)
							source_file = filename;
					}
				}
				const int previous = operations->getCurrentIndex();
				failure = applyExternalEdit(model, operations, table, identity(), description.toPlainText(), key_description.toPlainText(), source_file);
				changed = previous != operations->getCurrentIndex();
			}
			else
				failure = createExternalTable(model, operations, model->getSchema(schemas.currentText()), identity(),
											  description.toPlainText(), key_description.toPlainText(), position, scene_index);
			if(failure.isEmpty())
			{
				changed = changed || !table;
				form.accept();
			}
			else
				error.setText(failure);
		}
		catch(Exception &failure)
		{
			error.setText(failure.getErrorMessage());
		}
	});
	form.resize(table ? 540 : 760, 460);
	form.exec();
	if(open_requested)
		emit parent->s_openExternalSourceRequested(saved_source.source_file, saved_source.source_table);
	return changed;
}
