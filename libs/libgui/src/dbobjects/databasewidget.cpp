/*
# PostgreSQL Database Modeler (pgModeler)
#
# (c) Copyright 2006-2026 - Raphael Araújo e Silva <raphael@pgmodeler.io>
#
# DEVELOPMENT, MAINTENANCE AND COMMERCIAL DISTRIBUTION BY:
# Nullptr Labs Software e Tecnologia LTDA <contact@nullptrlabs.io>
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation version 3.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# The complete text of GPLv3 is at LICENSE file on source code root directory.
# Also, you can get the complete GNU General Public License at <http://www.gnu.org/licenses/>
*/

#include "databasewidget.h"
#include "mdmrelationshipform.h"
#include <QHeaderView>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

DatabaseWidget::DatabaseWidget(QWidget *parent): BaseObjectWidget(parent, ObjectType::Database)
{
	Ui_DatabaseWidget::setupUi(this);

	def_schema_sel = new ObjectSelectorWidget(ObjectType::Schema, this);
	def_collation_sel = new ObjectSelectorWidget(ObjectType::Collation, this);
	def_owner_sel = new ObjectSelectorWidget(ObjectType::Role, this);
	def_tablespace_sel = new ObjectSelectorWidget(ObjectType::Tablespace, this);

	QFrame *frame = generateInformationFrame(tr("The fields <strong>LC_COLLATE</strong> and <strong>LC_CTYPE</strong> have pre-configured values based upon the running system. You can freely modify those values if you intend to export the model to another host."));
	frame->setParent(attributes_tab);
	settings_grid->addWidget(frame, settings_grid->count() + 1, 0, 1, 0);

	frame = generateInformationFrame(tr("Use the above fields to specify the default denpendency objects assigned to new objects created on the database model. Leaving any field empty will cause PostgreSQL to use the default values when exporting the model."));
	frame->setParent(def_objects_tab);

	def_collation_lt->addWidget(def_collation_sel);
	def_schema_lt->addWidget(def_schema_sel);
	def_owner_lt->addWidget(def_owner_sel);
	def_tablespace_lt->addWidget(def_tablespace_sel);
	def_objects_grid->addWidget(frame, def_objects_grid->count() + 1, 0, 1, 0);

	auto *root_tab = new QWidget(db_attributes_tbw);
	auto *root_layout = new QVBoxLayout(root_tab);
	mdm_roots = new QTableWidget(0, 2, root_tab);
	mdm_roots->setObjectName(QStringLiteral("mdm_default_roots"));
	mdm_roots->setHorizontalHeaderLabels({tr("Name"), tr("Mnemonic")});
	mdm_roots->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
	mdm_roots->verticalHeader()->hide();
	mdm_roots->setSelectionBehavior(QAbstractItemView::SelectRows);
	mdm_roots->setSelectionMode(QAbstractItemView::SingleSelection);
	root_layout->addWidget(mdm_roots);
	auto *root_buttons = new QHBoxLayout;
	auto *add_root = new QPushButton(tr("Add root"), root_tab);
	auto *remove_root = new QPushButton(tr("Remove root"), root_tab);
	add_root->setObjectName(QStringLiteral("mdm_add_root"));
	remove_root->setObjectName(QStringLiteral("mdm_remove_root"));
	root_buttons->addWidget(add_root);
	root_buttons->addWidget(remove_root);
	root_buttons->addStretch();
	root_layout->addLayout(root_buttons);
	remove_root->setEnabled(false);
	connect(mdm_roots, &QTableWidget::itemSelectionChanged, this, [this, remove_root]() {
		remove_root->setEnabled(!mdm_roots->selectedItems().isEmpty());
	});
	connect(add_root, &QPushButton::clicked, this, [this]() {
		addRootRow();
		const int row = mdm_roots->rowCount() - 1;
		mdm_roots->setCurrentCell(row, 0);
		mdm_roots->setFocus();
	});
	connect(remove_root, &QPushButton::clicked, this, [this]() { mdm_roots->removeRow(mdm_roots->currentRow()); });
	db_attributes_tbw->addTab(root_tab, tr("Root modules"));

	configureTabbedLayout(db_attributes_tbw);

	QStringList loc_list, encodings;

	//Configures the encoding combobox
	encodings = EncodingType::getTypes();
	encodings.push_front(tr("Default"));
	encoding_cmb->addItems(encodings);

	//Configures the localizations combobox
	for(int i = QLocale::C; i <= QLocale::Zulu; i++)
	{
		for(int i1 = QLocale::Afghanistan; i1 <= QLocale::Zimbabwe; i1++)
			loc_list.append(QLocale(static_cast<QLocale::Language>(i), static_cast<QLocale::Country>(i1)).name());
	}

	loc_list.removeDuplicates();
	loc_list.sort();
	loc_list.push_front(tr("Default"));

	lccollate_cmb->addItems(loc_list);
	lcctype_cmb->addItems(loc_list);

	setMinimumSize(700, 500);
}

void DatabaseWidget::addRootRow(const QString &name, const QString &mnemonic)
{
	const int row = mdm_roots->rowCount();
	mdm_roots->insertRow(row);
	mdm_roots->setItem(row, 0, new QTableWidgetItem(name));
	auto *item = new QTableWidgetItem(mnemonic);
	item->setData(Qt::UserRole, mnemonic);
	mdm_roots->setItem(row, 1, item);
}

void DatabaseWidget::setAttributes(DatabaseModel *model, OperationList *operations)
{
	if(!model)
		return;

	int idx = 0;

	connlim_sb->setValue(model->getConnectionLimit());
	templatedb_edt->setText(model->getTemplateDB());
	author_edt->setText(model->getAuthor());

	idx=encoding_cmb->findText(~model->getEncoding());
	if(idx < 0) idx=0;
	encoding_cmb->setCurrentIndex(idx);

	if(!model->getLocalization(Collation::LcCollate).isEmpty())
		lccollate_cmb->setCurrentText(model->getLocalization(Collation::LcCollate));

	if(!model->getLocalization(Collation::LcCtype).isEmpty())
		lcctype_cmb->setCurrentText(model->getLocalization(Collation::LcCtype));

	def_schema_sel->setModel(model);
	def_schema_sel->setSelectedObject(model->getDefaultObject(ObjectType::Schema));

	def_collation_sel->setModel(model);
	def_collation_sel->setSelectedObject(model->getDefaultObject(ObjectType::Collation));

	def_owner_sel->setModel(model);
	def_owner_sel->setSelectedObject(model->getDefaultObject(ObjectType::Role));

	def_tablespace_sel->setModel(model);
	def_tablespace_sel->setSelectedObject(model->getDefaultObject(ObjectType::Tablespace));

	allow_conn_chk->setChecked(model->isAllowConnections());
	is_template_chk->setChecked(model->isTemplate());

	gen_sql_dis_objs_chk->setChecked(model->isGenDisabledObjsCode());

	root_operations = operations;
	mdm_roots->setRowCount(0);
	for(auto *root : Mdm::defaultRoots(model))
		addRootRow(root->getName().chopped(2), Mdm::describe(root)->mnemonic);
	mdm_roots->parentWidget()->setEnabled(operations && !model->isProtected());

	BaseObjectWidget::setAttributes(model, model, nullptr);
}

void DatabaseWidget::applyConfiguration()
{
	try
	{
		if(root_operations)
		{
			std::vector<Mdm::RootSetting> roots;
			for(int row = 0; row < mdm_roots->rowCount(); ++row)
			{
				const auto *mnemonic = mdm_roots->item(row, 1);
				roots.push_back({mnemonic->data(Qt::UserRole).toString(), mdm_roots->item(row, 0)->text().trimmed(),
								 mnemonic->text().trimmed()});
			}
			const auto error = Mdm::configureDefaultRoots(model, root_operations, def_schema_sel->getSelectedObject(), roots);
			if(!error.isEmpty())
			{
				QMessageBox::warning(this, tr("Root modules"), error);
				return;
			}
		}

		//Apply the basic configurations
		BaseObjectWidget::applyConfiguration();

		model->setAuthor(author_edt->text().toUtf8());
		model->setTemplateDB(templatedb_edt->text());
		model->setConnectionLimit(connlim_sb->value());

		if(encoding_cmb->currentIndex() > 0)
			model->setEncoding(EncodingType(encoding_cmb->currentText()));
		else
			model->setEncoding(EncodingType(EncodingType::Null));

		if(lccollate_cmb->currentText()!=tr("Default"))
			model->setLocalization(Collation::LcCollate, lccollate_cmb->currentText());
		else
			model->setLocalization(Collation::LcCollate, "");

		if(lcctype_cmb->currentText()!=tr("Default"))
			model->setLocalization(Collation::LcCtype, lcctype_cmb->currentText());
		else
			model->setLocalization(Collation::LcCtype, "");

		model->setDefaultObject(def_schema_sel->getSelectedObject(), ObjectType::Schema);
		model->setDefaultObject(def_owner_sel->getSelectedObject(), ObjectType::Role);
		model->setDefaultObject(def_collation_sel->getSelectedObject(), ObjectType::Collation);
		model->setDefaultObject(def_tablespace_sel->getSelectedObject(), ObjectType::Tablespace);
		model->setIsTemplate(is_template_chk->isChecked());
		model->setAllowConnections(allow_conn_chk->isChecked());
		model->setGenDisabledObjsCode(gen_sql_dis_objs_chk->isChecked());

		finishConfiguration();
	}
	catch(Exception &e)
	{
		throw Exception(e.getErrorMessage(),e.getErrorCode(),PGM_FUNC,PGM_FILE,PGM_LINE, &e);
	}
}

QString DatabaseWidget::getSQLCodePreview()
{
	/* TODO: before generate the code we need to apply the current settings to the object
	 * or create a new instance so we can apply the values in the form in it and then
	 * generate the code */
	return dynamic_cast<DatabaseModel *>(object)->__getSourceCode(SchemaParser::SqlCode);
}
