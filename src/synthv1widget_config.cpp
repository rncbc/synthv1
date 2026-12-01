// synthv1widget_config.cpp
//
/****************************************************************************
   Copyright (C) 2012-2026, rncbc aka Rui Nuno Capela. All rights reserved.

   This program is free software; you can redistribute it and/or
   modify it under the terms of the GNU General Public License
   as published by the Free Software Foundation; either version 2
   of the License, or (at your option) any later version.

   This program is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
   GNU General Public License for more details.

   You should have received a copy of the GNU General Public License along
   with this program; if not, write to the Free Software Foundation, Inc.,
   51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.

*****************************************************************************/

#include "synthv1widget_config.h"
#include "synthv1widget_param.h"

#include "synthv1widget_palette.h"

#include "synthv1widget.h"

#include "synthv1_ui.h"

#include "synthv1_controls.h"
#include "synthv1_programs.h"

#include "ui_synthv1widget_config.h"

#include <QPushButton>
#include <QComboBox>

#include <QMessageBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QUrl>

#include <QMenu>

#include <QStyleFactory>


// Default (empty/blank) name.
static const char *g_pszDefName = QT_TRANSLATE_NOOP("synthv1widget_config", "(default)");


//----------------------------------------------------------------------------
// synthv1widget_config -- UI wrapper form.

// ctor.
synthv1widget_config::synthv1widget_config (
	synthv1widget *pParent, synthv1_ui *pSynthUi )
	: QDialog(pParent), p_ui(new Ui::synthv1widget_config), m_ui(*p_ui),
		m_pSynthUi(pSynthUi)
{
	// Setup UI struct...
	m_ui.setupUi(this);
#if QT_VERSION < QT_VERSION_CHECK(6, 1, 0)
	QDialog::setWindowIcon(QIcon(":/images/synthv1.png"));
#endif

	// Note names.
	QStringList notes;
	for (int note = 0; note < 128; ++note)
		notes << synthv1_ui::noteName(note);
	m_ui.TuningRefNoteComboBox->insertItems(0, notes);

	// Tuning specifics setup...
	m_ui.TuningTabBar->addTab(tr("&Global"));
	m_ui.TuningTabBar->addTab(tr("&Instance"));

	// Custom style theme.
	m_pStyle = nullptr;

	// Dialog dirty flags.
	m_iDirtyCustom    = 0;
	m_iDirtyTuning    = 0;
	m_iDirtyControls  = 0;
	m_iDirtyPrograms  = 0;
	m_iDirtyPresets   = 0;
	m_iDirtyEQPresets = 0;
	m_iDirtyOptions   = 0;

	// Whether presets exist...
	m_bPresets = false;

	m_iLoadPreset = 0;

	// EQ preset local copies.
	m_iDefaultEQPreset = 0;

	// Setup options...
	synthv1_config *pConfig = synthv1_config::getInstance();
	if (pConfig && m_pSynthUi) {
		const bool bPlugin = m_pSynthUi->isPlugin();
		m_ui.PresetsPreviewCheckBox->setChecked(pConfig->bPresetsPreview);
		m_ui.ProgramsPreviewCheckBox->setChecked(pConfig->bProgramsPreview);
		m_ui.UseNativeDialogsCheckBox->setChecked(pConfig->bUseNativeDialogs);
		m_ui.KnobDialModeComboBox->setCurrentIndex(pConfig->iKnobDialMode);
		m_ui.KnobEditModeComboBox->setCurrentIndex(pConfig->iKnobEditMode);
		m_ui.RandomizePercentSpinBox->setValue(pConfig->fRandomizePercent);
		// Custom display options (only for no-plugin forms)...
		m_ui.CustomStyleThemeTextLabel->setEnabled(!bPlugin);
		m_ui.CustomStyleThemeComboBox->setEnabled(!bPlugin);
		resetCustomColorThemes(pConfig->sCustomColorTheme);
		resetCustomStyleThemes(pConfig->sCustomStyleTheme);
		// Custom color theme is somewath special...
		const QString& sCustomColorTheme = pConfig->sCustomColorTheme;
		if (!pConfig->sCustomColorTheme.isEmpty()) {
			QPalette pal;
			if (synthv1widget_palette::namedPalette(
					pConfig, pConfig->sCustomColorTheme, pal)) {
				m_ui.CustomPreviewFrame->setPalette(pal);
			}
		}
		// Load presets database...
		synthv1_presets *pPresets = &(pConfig->presets);
		m_bPresets = !pPresets->isEmpty();
		m_ui.PresetsTreeWidget->loadPresets(pPresets);
		m_ui.PresetsTreeWidget->setPresetItem(pConfig->sPreset);
		m_ui.PresetsPreviewCheckBox->setEnabled(!bPlugin && m_bPresets);
		// Load controllers database...
		synthv1_controls *pControls = m_pSynthUi->controls();
		if (pControls) {
			m_ui.ControlsTreeWidget->loadControls(pControls);
			m_ui.ControlsEnabledCheckBox->setEnabled(bPlugin);
			m_ui.ControlsEnabledCheckBox->setChecked(pControls->enabled());
		}
		// Load programs database...
		synthv1_programs *pPrograms = m_pSynthUi->programs();
		if (pPrograms) {
			m_ui.ProgramsTreeWidget->loadPrograms(pPrograms);
			m_ui.ProgramsEnabledCheckBox->setEnabled(bPlugin && m_bPresets);
			m_ui.ProgramsPreviewCheckBox->setEnabled(!bPlugin && m_bPresets);
			m_ui.ProgramsEnabledCheckBox->setChecked(pPrograms->enabled());
		}
		// Initialize conveniency options...
		loadComboBoxHistory(m_ui.TuningScaleFileComboBox);
		loadComboBoxHistory(m_ui.TuningKeyMapFileComboBox);
		// Micro-tonal tuning settings...
		const int iTuningTab = (m_pSynthUi->isTuningEnabled() ? 1 : 0);
		m_ui.TuningTabBar->setCurrentIndex(iTuningTab);
		tuningTabChanged(iTuningTab);
		// EQ presets — take a local deep copy...
		m_eq_presets = pConfig->eq_presets;
		synthv1_eq_preset slot;
		compressEQPreset(slot, tr("Compress/EQ Legacy"));
		m_eq_presets.prepend(slot);
		m_iDefaultEQPreset = pConfig->iDefaultEQPreset;
	}

	// Signal/slots connections...
	QObject::connect(m_ui.ControlsAddItemToolButton,
		SIGNAL(clicked()),
		SLOT(controlsAddItem()));
	QObject::connect(m_ui.ControlsEditToolButton,
		SIGNAL(clicked()),
		SLOT(controlsEditItem()));
	QObject::connect(m_ui.ControlsDeleteToolButton,
		SIGNAL(clicked()),
		SLOT(controlsDeleteItem()));

	QObject::connect(m_ui.ControlsTreeWidget,
		SIGNAL(currentItemChanged(QTreeWidgetItem *, QTreeWidgetItem *)),
		SLOT(controlsCurrentChanged()));
	QObject::connect(m_ui.ControlsTreeWidget,
		SIGNAL(itemChanged(QTreeWidgetItem *, int)),
		SLOT(controlsChanged()));

	QObject::connect(m_ui.ControlsEnabledCheckBox,
		SIGNAL(toggled(bool)),
		SLOT(controlsEnabled(bool)));

	QObject::connect(m_ui.ProgramsAddBankToolButton,
		SIGNAL(clicked()),
		SLOT(programsAddBankItem()));
	QObject::connect(m_ui.ProgramsAddItemToolButton,
		SIGNAL(clicked()),
		SLOT(programsAddItem()));
	QObject::connect(m_ui.ProgramsEditToolButton,
		SIGNAL(clicked()),
		SLOT(programsEditItem()));
	QObject::connect(m_ui.ProgramsDeleteToolButton,
		SIGNAL(clicked()),
		SLOT(programsDeleteItem()));

	QObject::connect(m_ui.ProgramsAddPresetsToolButton,
		SIGNAL(clicked()),
		SLOT(programsAddPresetItems()));

	QObject::connect(m_ui.ProgramsTreeWidget,
		SIGNAL(currentItemChanged(QTreeWidgetItem *, QTreeWidgetItem *)),
		SLOT(programsCurrentChanged()));
	QObject::connect(m_ui.ProgramsTreeWidget,
		SIGNAL(itemChanged(QTreeWidgetItem *, int)),
		SLOT(programsChanged()));
	QObject::connect(m_ui.ProgramsTreeWidget,
		SIGNAL(itemActivated(QTreeWidgetItem *, int)),
		SLOT(programsActivated()));

	QObject::connect(m_ui.ProgramsEnabledCheckBox,
		SIGNAL(toggled(bool)),
		SLOT(programsEnabled(bool)));

	QObject::connect(m_ui.PresetsAddBankToolButton,
		SIGNAL(clicked()),
		SLOT(presetsAddBankItem()));
	QObject::connect(m_ui.PresetsAddItemToolButton,
		SIGNAL(clicked()),
		SLOT(presetsAddItem()));
	QObject::connect(m_ui.PresetsRenameToolButton,
		SIGNAL(clicked()),
		SLOT(presetsRenameItem()));
	QObject::connect(m_ui.PresetsRemoveToolButton,
		SIGNAL(clicked()),
		SLOT(presetsRemoveItem()));

	QObject::connect(m_ui.PresetsImportToolButton,
		SIGNAL(clicked()),
		SLOT(presetsImportItems()));
	QObject::connect(m_ui.PresetsExportToolButton,
		SIGNAL(clicked()),
		SLOT(presetsExportItems()));

	QObject::connect(m_ui.PresetsTreeWidget,
		SIGNAL(currentItemChanged(QTreeWidgetItem *, QTreeWidgetItem *)),
		SLOT(presetsCurrentChanged()));
	QObject::connect(m_ui.PresetsTreeWidget,
		SIGNAL(itemChanged(QTreeWidgetItem *, int)),
		SLOT(presetsChanged()));
	QObject::connect(m_ui.PresetsTreeWidget,
		SIGNAL(itemActivated(QTreeWidgetItem *, int)),
		SLOT(presetsActivated()));

	// Custom context menu...
	m_ui.ControlsTreeWidget->setContextMenuPolicy(Qt::CustomContextMenu);
	m_ui.ProgramsTreeWidget->setContextMenuPolicy(Qt::CustomContextMenu);
	m_ui.PresetsTreeWidget->setContextMenuPolicy(Qt::CustomContextMenu);

	QObject::connect(m_ui.ControlsTreeWidget,
		SIGNAL(customContextMenuRequested(const QPoint&)),
		SLOT(controlsContextMenuRequested(const QPoint&)));
	QObject::connect(m_ui.ProgramsTreeWidget,
		SIGNAL(customContextMenuRequested(const QPoint&)),
		SLOT(programsContextMenuRequested(const QPoint&)));
	QObject::connect(m_ui.PresetsTreeWidget,
		SIGNAL(customContextMenuRequested(const QPoint&)),
		SLOT(presetsContextMenuRequested(const QPoint&)));

	// Tuning slots...
	QObject::connect(m_ui.TuningTabBar,
		SIGNAL(currentChanged(int)),
		SLOT(tuningTabChanged(int)));
	QObject::connect(m_ui.TuningEnabledCheckBox,
		SIGNAL(toggled(bool)),
		SLOT(tuningChanged()));
	QObject::connect(m_ui.TuningRefNoteComboBox,
		SIGNAL(activated(int)),
		SLOT(tuningChanged()));
	QObject::connect(m_ui.TuningRefPitchSpinBox,
		SIGNAL(valueChanged(double)),
		SLOT(tuningChanged()));
	QObject::connect(m_ui.TuningRefNotePushButton,
		SIGNAL(clicked()),
		SLOT(tuningRefNoteClicked()));
	QObject::connect(m_ui.TuningScaleFileComboBox,
		SIGNAL(activated(int)),
		SLOT(tuningChanged()));
	QObject::connect(m_ui.TuningScaleFileToolButton,
		SIGNAL(clicked()),
		SLOT(tuningScaleFileClicked()));
	QObject::connect(m_ui.TuningKeyMapFileToolButton,
		SIGNAL(clicked()),
		SLOT(tuningKeyMapFileClicked()));
	QObject::connect(m_ui.TuningKeyMapFileComboBox,
		SIGNAL(activated(int)),
		SLOT(tuningChanged()));

	// EQ preset slots...
	QObject::connect(m_ui.CompressEQPresetNameLineEdit,
		SIGNAL(textEdited(const QString&)),
		SLOT(compressEQPresetNameChanged(const QString&)));
	QObject::connect(m_ui.CompressEQPresetListWidget,
		SIGNAL(currentRowChanged(int)),
		SLOT(compressEQPresetCurrentChanged()));
	QObject::connect(m_ui.CompressEQPresetAddToolButton,
		SIGNAL(clicked()),
		SLOT(compressEQPresetAddItem()));
	QObject::connect(m_ui.CompressEQPresetDeleteToolButton,
		SIGNAL(clicked()),
		SLOT(compressEQPresetDeleteItem()));
	QObject::connect(m_ui.CompressEQPresetDefaultToolButton,
		SIGNAL(clicked()),
		SLOT(compressEQPresetDefaultItem()));
	QObject::connect(m_ui.CompressEQAttackSpinBox,
		SIGNAL(valueChanged(double)),
		SLOT(compressEQPresetItemChanged()));
	QObject::connect(m_ui.CompressEQReleaseSpinBox,
		SIGNAL(valueChanged(double)),
		SLOT(compressEQPresetItemChanged()));
	QObject::connect(m_ui.CompressEQLowFreqSpinBox,
		SIGNAL(valueChanged(double)),
		SLOT(compressEQPresetItemChanged()));
	QObject::connect(m_ui.CompressEQLowQSpinBox,
		SIGNAL(valueChanged(double)),
		SLOT(compressEQPresetItemChanged()));
	QObject::connect(m_ui.CompressEQLowGainSpinBox,
		SIGNAL(valueChanged(double)),
		SLOT(compressEQPresetItemChanged()));
	QObject::connect(m_ui.CompressEQMidFreqSpinBox,
		SIGNAL(valueChanged(double)),
		SLOT(compressEQPresetItemChanged()));
	QObject::connect(m_ui.CompressEQMidQSpinBox,
		SIGNAL(valueChanged(double)),
		SLOT(compressEQPresetItemChanged()));
	QObject::connect(m_ui.CompressEQMidGainSpinBox,
		SIGNAL(valueChanged(double)),
		SLOT(compressEQPresetItemChanged()));
	QObject::connect(m_ui.CompressEQHighFreqSpinBox,
		SIGNAL(valueChanged(double)),
		SLOT(compressEQPresetItemChanged()));
	QObject::connect(m_ui.CompressEQHighQSpinBox,
		SIGNAL(valueChanged(double)),
		SLOT(compressEQPresetItemChanged()));
	QObject::connect(m_ui.CompressEQHighGainSpinBox,
		SIGNAL(valueChanged(double)),
		SLOT(compressEQPresetItemChanged()));

	// Custom themes slots...
	QObject::connect(m_ui.CustomColorThemeComboBox,
		SIGNAL(activated(int)),
		SLOT(customColorThemeChanged(int)));
	QObject::connect(m_ui.CustomColorThemeToolButton,
		SIGNAL(clicked()),
		SLOT(editCustomColorThemes()));
	QObject::connect(m_ui.CustomStyleThemeComboBox,
		SIGNAL(activated(int)),
		SLOT(customStyleThemeChanged(int)));

	// Options slots...
	QObject::connect(m_ui.PresetsPreviewCheckBox,
		SIGNAL(toggled(bool)),
		SLOT(optionsChanged()));
	QObject::connect(m_ui.ProgramsPreviewCheckBox,
		SIGNAL(toggled(bool)),
		SLOT(optionsChanged()));
	QObject::connect(m_ui.UseNativeDialogsCheckBox,
		SIGNAL(toggled(bool)),
		SLOT(optionsChanged()));
	QObject::connect(m_ui.KnobDialModeComboBox,
		SIGNAL(activated(int)),
		SLOT(optionsChanged()));
	QObject::connect(m_ui.KnobEditModeComboBox,
		SIGNAL(activated(int)),
		SLOT(optionsChanged()));
	QObject::connect(m_ui.RandomizePercentSpinBox,
		SIGNAL(valueChanged(double)),
		SLOT(optionsChanged()));

	// Dialog commands...
	QObject::connect(m_ui.DialogButtonBox,
		SIGNAL(accepted()),
		SLOT(accept()));
	QObject::connect(m_ui.DialogButtonBox,
		SIGNAL(rejected()),
		SLOT(reject()));

	// Populate EQ preset list widget.
	compressEQPresetRefresh();

	m_ui.CompressEQPresetListWidget->setCurrentRow(m_iDefaultEQPreset);

	// Done.
	stabilize();
}


// dtor.
synthv1widget_config::~synthv1widget_config (void)
{
	if (m_pStyle) delete m_pStyle;

	delete p_ui;
}


synthv1_ui *synthv1widget_config::ui_instance (void) const
{
	return m_pSynthUi;
}


// controllers command slots.
void synthv1widget_config::controlsAddItem (void)
{
	m_ui.ControlsTreeWidget->addControlItem();

	controlsChanged();
}


void synthv1widget_config::controlsEditItem (void)
{
	QTreeWidgetItem *pItem = m_ui.ControlsTreeWidget->currentItem();
	if (pItem)
		m_ui.ControlsTreeWidget->editItem(pItem, 0);

	controlsChanged();
}


void synthv1widget_config::controlsDeleteItem (void)
{
	QTreeWidgetItem *pItem = m_ui.ControlsTreeWidget->currentItem();
	if (pItem)
		delete pItem;

	controlsChanged();
}


// controllers janitorial slots.
void synthv1widget_config::controlsCurrentChanged (void)
{
	stabilize();
}


void synthv1widget_config::controlsContextMenuRequested ( const QPoint& pos )
{
	QTreeWidgetItem *pItem = m_ui.ControlsTreeWidget->currentItem();

	QMenu menu(this);
	QAction *pAction;

	bool bEnabled = (m_pSynthUi && m_pSynthUi->controls() != nullptr);

	pAction = menu.addAction(QIcon(":/images/synthv1_preset.png"),
		tr("&Add Controller"), this, SLOT(controlsAddItem()));
	pAction->setEnabled(bEnabled);

	menu.addSeparator();

	bEnabled = bEnabled && (pItem != nullptr);

	pAction = menu.addAction(QIcon(":/images/presetEdit.png"),
		tr("&Edit"), this, SLOT(controlsEditItem()));
	pAction->setEnabled(bEnabled);

	menu.addSeparator();

	pAction = menu.addAction(QIcon(":/images/presetDelete.png"),
		tr("&Delete"), this, SLOT(controlsDeleteItem()));
	pAction->setEnabled(bEnabled);

	menu.exec(m_ui.ControlsTreeWidget->mapToGlobal(pos));
}


void synthv1widget_config::controlsEnabled ( bool bOn )
{
	if (m_pSynthUi) {
		synthv1_controls *pControls = m_pSynthUi->controls();
		if (pControls && m_pSynthUi->isPlugin())
			pControls->enabled(bOn);
	}

	controlsChanged();
}


void synthv1widget_config::controlsChanged (void)
{
	++m_iDirtyControls;

	stabilize();
}


// programs command slots.
void synthv1widget_config::programsAddBankItem (void)
{
	m_ui.ProgramsTreeWidget->addBankItem();

	programsChanged();
}


void synthv1widget_config::programsAddItem (void)
{
	m_ui.ProgramsTreeWidget->addProgramItem();

	programsChanged();
}


void synthv1widget_config::programsEditItem (void)
{
	QTreeWidgetItem *pItem = m_ui.ProgramsTreeWidget->currentItem();
	if (pItem)
		m_ui.ProgramsTreeWidget->editItem(pItem, 1);

	programsChanged();
}


void synthv1widget_config::programsDeleteItem (void)
{
	QTreeWidgetItem *pItem = m_ui.ProgramsTreeWidget->currentItem();
	if (pItem)
		delete pItem;

	programsChanged();
}


void synthv1widget_config::programsAddPresetItems (void)
{
	// Get the presets...
	synthv1_presets presets;
	m_ui.PresetsTreeWidget->savePresets(&presets);
	m_ui.ProgramsTreeWidget->addPresetItems(&presets);

	programsChanged();
}


// presets command slots.
void synthv1widget_config::presetsAddBankItem (void)
{
	m_ui.PresetsTreeWidget->addBankItem();

	presetsChanged();
}


void synthv1widget_config::presetsAddItem (void)
{
	synthv1_config *pConfig = synthv1_config::getInstance();
	if (pConfig) {
		m_ui.PresetsTreeWidget->setPresetDir(pConfig->sPresetDir);
		m_ui.PresetsTreeWidget->setPresetExt(PROJECT_NAME);
		m_ui.PresetsTreeWidget->setDontUseNativeDialogs(
			pConfig->bDontUseNativeDialogs);
	}

	m_ui.PresetsTreeWidget->addPresetItem();

	presetsChanged();
}


void synthv1widget_config::presetsRenameItem (void)
{
	QTreeWidgetItem *pItem = m_ui.PresetsTreeWidget->currentItem();
	if (pItem)
		m_ui.PresetsTreeWidget->editItem(pItem, 0);

	presetsChanged();
}


void synthv1widget_config::presetsRemoveItem (void)
{
	QTreeWidgetItem *pItem = m_ui.PresetsTreeWidget->currentItem();
	if (pItem)
		delete pItem;

	presetsChanged();
}


void synthv1widget_config::presetsImportItems (void)
{
	synthv1_config *pConfig = synthv1_config::getInstance();
	if (pConfig == nullptr)
		return;

	QString sFilename;

	const QString  sExt(PROJECT_NAME ".conf");
	const QString& sTitle = tr("Import Bank/Presets");

	QStringList filters;
	filters.append(tr("Bank/Preset files (*.%1)").arg(sExt));
	filters.append(tr("All files (*.*)"));
	const QString& sFilter = filters.join(";;");

	QWidget *pParentWidget = nullptr;
	QFileDialog::Options options;
	if (pConfig->bDontUseNativeDialogs) {
		options |= QFileDialog::DontUseNativeDialog;
		pParentWidget = QWidget::window();
	}
#if 1//QT_VERSION < QT_VERSION_CHECK(4, 4, 0)
	sFilename = QFileDialog::getOpenFileName(pParentWidget,
		sTitle, pConfig->sPresetDir, sFilter, nullptr, options);
#else
	QFileDialog fileDialog(pParentWidget,
		sTitle, pConfig->sPresetDir, sFilter);
	fileDialog.setAcceptMode(QFileDialog::AcceptOpen);
	fileDialog.setFileMode(QFileDialog::ExistingFiles);
	fileDialog.setDefaultSuffix(pConfig->sPresetExt);
	QList<QUrl> urls(fileDialog.sidebarUrls());
	urls.append(QUrl::fromLocalFile(pConfig->sPresetDir));
	fileDialog.setSidebarUrls(urls);
	fileDialog.setOptions(options);
	if (fileDialog.exec())
		sFilename = fileDialog.selectedFiles().first();
#endif

	if (sFilename.isEmpty())
		return;

	const QString& sPreset
		= m_ui.PresetsTreeWidget->currentPreset();

	synthv1_presets presets;
	m_ui.PresetsTreeWidget->savePresets(&presets);
	synthv1_config::importPresets(sFilename, &presets);
	m_ui.PresetsTreeWidget->loadPresets(&presets);

	m_ui.PresetsTreeWidget->setPresetItem(sPreset);

	stabilize();
}


void synthv1widget_config::presetsExportItems (void)
{
	synthv1_config *pConfig = synthv1_config::getInstance();
	if (pConfig == nullptr)
		return;

	QString sFilename;

	const QString  sExt(PROJECT_NAME ".conf");
	const QString& sTitle = tr("Export Bank/Presets");

	QStringList filters;
	filters.append(tr("Bank/Preset files (*.%1)").arg(sExt));
	filters.append(tr("All files (*.*)"));
	const QString& sFilter = filters.join(";;");

	QWidget *pParentWidget = nullptr;
	QFileDialog::Options options;
	if (pConfig->bDontUseNativeDialogs) {
		options |= QFileDialog::DontUseNativeDialog;
		pParentWidget = QWidget::window();
	}
#if 1//QT_VERSION < QT_VERSION_CHECK(4, 4, 0)
	sFilename = QFileDialog::getSaveFileName(pParentWidget,
		sTitle, pConfig->sPresetDir, sFilter, nullptr, options);
#else
	QFileDialog fileDialog(pParentWidget,
		sTitle, pConfig->sPresetDir, sFilter);
	fileDialog.setAcceptMode(QFileDialog::AcceptSave);
	fileDialog.setFileMode(QFileDialog::AnyFiles);
	fileDialog.setDefaultSuffix(pConfig->sPresetExt);
	QList<QUrl> urls(fileDialog.sidebarUrls());
	urls.append(QUrl::fromLocalFile(pConfig->sPresetDir));
	fileDialog.setSidebarUrls(urls);
	fileDialog.setOptions(options);
	if (fileDialog.exec())
		sFilename = fileDialog.selectedFiles().first();
#endif

	if (sFilename.isEmpty())
		return;

	if (QFileInfo(sFilename).completeSuffix() != sExt)
		sFilename += '.' + sExt;

	synthv1_presets presets;
	m_ui.PresetsTreeWidget->savePresets(&presets);
	synthv1_config::exportPresets(sFilename, &presets);

	stabilize();
}


// programs janitor slots.
void synthv1widget_config::programsCurrentChanged (void)
{
	stabilize();
}


void synthv1widget_config::programsContextMenuRequested ( const QPoint& pos )
{
	QTreeWidgetItem *pItem = m_ui.ProgramsTreeWidget->currentItem();

	QMenu menu(this);
	QAction *pAction;

	bool bEnabled = (m_pSynthUi && m_pSynthUi->programs() != nullptr);

	pAction = menu.addAction(QIcon(":/images/presetBank.png"),
		tr("Add &Bank"), this, SLOT(programsAddBankItem()));
	pAction->setEnabled(bEnabled);

	pAction = menu.addAction(QIcon(":/images/synthv1_preset.png"),
		tr("&Add Program"), this, SLOT(programsAddItem()));
	pAction->setEnabled(bEnabled);

	menu.addSeparator();

	bEnabled = bEnabled && (pItem != nullptr);

	pAction = menu.addAction(QIcon(":/images/presetEdit.png"),
		tr("&Edit"), this, SLOT(programsEditItem()));
	pAction->setEnabled(bEnabled);

	menu.addSeparator();

	pAction = menu.addAction(QIcon(":/images/presetDelete.png"),
		tr("&Delete"), this, SLOT(programsDeleteItem()));
	pAction->setEnabled(bEnabled);

	menu.exec(m_ui.ProgramsTreeWidget->mapToGlobal(pos));
}


void synthv1widget_config::programsEnabled ( bool bOn )
{
	if (m_pSynthUi) {
		synthv1_programs *pPrograms = m_pSynthUi->programs();
		if (pPrograms && m_pSynthUi->isPlugin())
			pPrograms->enabled(bOn);
	}

	programsChanged();
}


void synthv1widget_config::programsChanged (void)
{
	++m_iDirtyPrograms;

	stabilize();
}


void synthv1widget_config::programsActivated (void)
{
	if (m_ui.ProgramsPreviewCheckBox->isChecked())
		loadPreset(m_ui.ProgramsTreeWidget->currentProgramName());

	stabilize();
}


// programs janitor slots.
void synthv1widget_config::presetsCurrentChanged (void)
{
	stabilize();
}


void synthv1widget_config::presetsContextMenuRequested ( const QPoint& pos )
{
	QTreeWidgetItem *pCurrentItem = m_ui.PresetsTreeWidget->currentItem();

	QMenu menu(this);
	QAction *action;

	action = menu.addAction(QIcon(":/images/presetBank.png"),
		tr("Add &Bank"), this, SLOT(presetsAddBankItem()));
	action->setEnabled(true);

	action = menu.addAction(QIcon(":/images/synthv1_preset.png"),
		tr("Add &Preset"), this, SLOT(presetsAddItem()));
	action->setEnabled(true);

	menu.addSeparator();

	action = menu.addAction(QIcon(":/images/presetEdit.png"),
		tr("&Rename"), this, SLOT(presetsRenameItem()));
	action->setEnabled(pCurrentItem != nullptr);

	menu.addSeparator();

	action = menu.addAction(QIcon(":/images/presetDelete.png"),
		tr("Re&move"), this, SLOT(presetsRemoveItem()));
	action->setEnabled(pCurrentItem != nullptr);

	menu.exec(m_ui.PresetsTreeWidget->mapToGlobal(pos));
}


void synthv1widget_config::presetsChanged (void)
{
	++m_iDirtyPresets;

	stabilize();
}


void synthv1widget_config::presetsActivated (void)
{
	if (m_ui.PresetsPreviewCheckBox->isChecked())
		loadPreset(m_ui.PresetsTreeWidget->currentPreset());

	stabilize();
}


// tuning command slots
void synthv1widget_config::tuningTabChanged ( int iTuningTab )
{
	// Prevent loss of some tuning changes here...
	if (m_iDirtyTuning > 0 &&
		QMessageBox::warning(this,
			tr("Warning"),
			tr("%1 tuning settings have been changed.\n\n"
			"Do you want to discard the changes?")
			.arg(m_ui.TuningTabBar->tabText(1 - iTuningTab).remove('&')),
			QMessageBox::Discard | QMessageBox::Cancel)
			== QMessageBox::Cancel) {
		const bool bBlockSignals = m_ui.TuningTabBar->blockSignals(true);
		m_ui.TuningTabBar->setCurrentIndex(1 - iTuningTab);
		m_ui.TuningTabBar->blockSignals(bBlockSignals);
		return;
	}

	if (iTuningTab == 0) {
		// Global (default) scope...
		synthv1_config *pConfig = synthv1_config::getInstance();
		if (pConfig) {
			m_ui.TuningEnabledCheckBox->setChecked(pConfig->bTuningEnabled);
			m_ui.TuningRefNoteComboBox->setCurrentIndex(pConfig->iTuningRefNote);
			m_ui.TuningRefPitchSpinBox->setValue(double(pConfig->fTuningRefPitch));
			setComboBoxCurrentItem(
				m_ui.TuningScaleFileComboBox,
				QFileInfo(pConfig->sTuningScaleFile));
			setComboBoxCurrentItem(
				m_ui.TuningKeyMapFileComboBox,
				QFileInfo(pConfig->sTuningKeyMapFile));
		}
	}
	else
	if (m_pSynthUi) {
		// Instance scope...
		m_ui.TuningEnabledCheckBox->setChecked(m_pSynthUi->isTuningEnabled());
		m_ui.TuningRefNoteComboBox->setCurrentIndex(m_pSynthUi->tuningRefNote());
		m_ui.TuningRefPitchSpinBox->setValue(double(m_pSynthUi->tuningRefPitch()));
		setComboBoxCurrentItem(
			m_ui.TuningScaleFileComboBox,
			QFileInfo(QString::fromUtf8(m_pSynthUi->tuningScaleFile())));
		setComboBoxCurrentItem(
			m_ui.TuningKeyMapFileComboBox,
			QFileInfo(QString::fromUtf8(m_pSynthUi->tuningKeyMapFile())));
	}

	// Reset tuning dirty flag...
	m_iDirtyTuning = 0;
}


void synthv1widget_config::tuningRefNoteClicked (void)
{
	m_ui.TuningRefNoteComboBox->setCurrentIndex(69);
	m_ui.TuningRefPitchSpinBox->setValue(double(440.0f));

	tuningChanged();
}


void synthv1widget_config::tuningScaleFileClicked (void)
{
	synthv1_config *pConfig = synthv1_config::getInstance();
	if (pConfig == nullptr)
		return;

	QString sTuningScaleFile = m_ui.TuningScaleFileComboBox->currentText();

	const QString  sExt("scl");
	const QString& sTitle  = tr("Open Scale File");

	QStringList filters;
	filters.append(tr("Scale files (*.%1)").arg(sExt));
	filters.append(tr("All files (*.*)"));
	const QString& sFilter = filters.join(";;");

	QWidget *pParentWidget = nullptr;
	QFileDialog::Options options;
	if (pConfig->bDontUseNativeDialogs) {
		options |= QFileDialog::DontUseNativeDialog;
		pParentWidget = QWidget::window();
	}
#if 1//QT_VERSION < QT_VERSION_CHECK(4, 4, 0)
	sTuningScaleFile = QFileDialog::getOpenFileName(pParentWidget,
		sTitle, pConfig->sTuningScaleDir, sFilter, nullptr, options);
#else
	QFileDialog fileDialog(pParentWidget,
		sTitle, sTuningScaleFile, sFilter);
	fileDialog.setAcceptMode(QFileDialog::AcceptOpen);
	fileDialog.setFileMode(QFileDialog::ExistingFiles);
	fileDialog.setDefaultSuffix(sExt);
	QList<QUrl> urls(fileDialog.sidebarUrls());
	urls.append(QUrl::fromLocalFile(pConfig->sTuningScaleDir));
	fileDialog.setSidebarUrls(urls);
	fileDialog.setOptions(options);
	if (fileDialog.exec())
		sTuningScaleFile = fileDialog.selectedFiles().first();
#endif

	if (!sTuningScaleFile.isEmpty()) {
		const QFileInfo info(sTuningScaleFile);
		if (setComboBoxCurrentItem(m_ui.TuningScaleFileComboBox, info)) {
			pConfig->sTuningScaleDir = info.absolutePath();
			tuningChanged();
		}
	}
}


void synthv1widget_config::tuningKeyMapFileClicked (void)
{
	synthv1_config *pConfig = synthv1_config::getInstance();
	if (pConfig == nullptr)
		return;

	QString sTuningKeyMapFile = m_ui.TuningKeyMapFileComboBox->currentText();

	const QString  sExt("kbm");
	const QString& sTitle  = tr("Open Key Map File");

	QStringList filters;
	filters.append(tr("Key Map files (*.%1)").arg(sExt));
	filters.append(tr("All files (*.*)"));
	const QString& sFilter = filters.join(";;");

	QWidget *pParentWidget = nullptr;
	QFileDialog::Options options;
	if (pConfig->bDontUseNativeDialogs) {
		options |= QFileDialog::DontUseNativeDialog;
		pParentWidget = QWidget::window();
	}
#if 1//QT_VERSION < QT_VERSION_CHECK(4, 4, 0)
	sTuningKeyMapFile = QFileDialog::getOpenFileName(pParentWidget,
		sTitle, pConfig->sTuningKeyMapDir, sFilter, nullptr, options);
#else
	QFileDialog fileDialog(pParentWidget,
		sTitle, sTuningKeyMapFile, sFilter);
	fileDialog.setAcceptMode(QFileDialog::AcceptOpen);
	fileDialog.setFileMode(QFileDialog::ExistingFiles);
	fileDialog.setDefaultSuffix(sExt);
	QList<QUrl> urls(fileDialog.sidebarUrls());
	urls.append(QUrl::fromLocalFile(pConfig->sTuningKeyMapDir));
	fileDialog.setSidebarUrls(urls);
	fileDialog.setOptions(options);
	if (fileDialog.exec())
		sTuningKeyMapFile = fileDialog.selectedFiles().first();
#endif

	if (!sTuningKeyMapFile.isEmpty()) {
		const QFileInfo info(sTuningKeyMapFile);
		if (setComboBoxCurrentItem(m_ui.TuningKeyMapFileComboBox, info)) {
			pConfig->sTuningKeyMapDir = info.absolutePath();
			tuningChanged();
		}
	}
}


void synthv1widget_config::tuningChanged (void)
{
	++m_iDirtyTuning;

	stabilize();
}


void synthv1widget_config::customChanged (void)
{
	++m_iDirtyCustom;

	stabilize();
}


// options slot.
void synthv1widget_config::optionsChanged (void)
{
	++m_iDirtyOptions;

	stabilize();
}


// Compress/EQ preset non-slots.

// Repopulate QListWidget from local eq_presets; mark default suffix.
void synthv1widget_config::compressEQPresetRefresh (void)
{
	const bool bBlockSignals
		= m_ui.CompressEQPresetListWidget->blockSignals(true);

	const int index = m_ui.CompressEQPresetListWidget->currentRow();
	m_ui.CompressEQPresetListWidget->clear();
	const int npresets = m_eq_presets.count();
	for (int i = 0; i < npresets; ++i) {
		const synthv1_eq_preset& slot = m_eq_presets.at(i);
		QString sLabel = slot.name;
		if (m_iDefaultEQPreset == i) {
			sLabel += ' ';
			sLabel += tr("(default)");
		}
		m_ui.CompressEQPresetListWidget->addItem(sLabel);
	}

	if (index >= 0 && index < m_ui.CompressEQPresetListWidget->count())
		m_ui.CompressEQPresetListWidget->setCurrentRow(index);

	m_ui.CompressEQPresetListWidget->blockSignals(bBlockSignals);
}


// Fill-in a new default item.
void synthv1widget_config::compressEQPreset (
	synthv1_eq_preset& slot, const QString& sName ) const
{
	slot.name    = sName;
	slot.attack  = 3.6f;
	slot.release = 150.0f;
	slot.low     = {  100.0f, 1.0f, 6.0f };
	slot.mid     = { 1000.0f, 1.0f, 3.0f };
	slot.high    = {10000.0f, 1.0f, 4.0f };
}


// Check whether an existing Compress/EQ item already exists.
int synthv1widget_config::compressEQPresetIndex ( const QString& sName ) const
{
	int index = 0;
	QListIterator<synthv1_eq_preset> iter(m_eq_presets);
	while (iter.hasNext()) {
		if (iter.next().name == sName)
			return index;
		++index;
	}

	return -1;
}


// Compress/EQ preset slots.

void synthv1widget_config::compressEQPresetNameChanged ( const QString& sName )
{
	const int index = compressEQPresetIndex(sName);
	if (index >= 0)
		m_ui.CompressEQPresetListWidget->setCurrentRow(index);

	compressEQPresetChanged();
}


// Load the selected list row's values into the edit widgets.
void synthv1widget_config::compressEQPresetCurrentChanged (void)
{
	const int index = m_ui.CompressEQPresetListWidget->currentRow();
	if (index < 0 || index >= m_eq_presets.count()) {
		stabilize();
		return;
	}

	const synthv1_eq_preset& slot = m_eq_presets.at(index);

	// Block signals to avoid spurious eqPresetChanged() calls while loading.
	m_ui.CompressEQPresetNameLineEdit->blockSignals(true);
	m_ui.CompressEQPresetNameLineEdit->setText(slot.name);
	m_ui.CompressEQPresetNameLineEdit->blockSignals(false);

	m_ui.CompressEQAttackSpinBox->blockSignals(true);
	m_ui.CompressEQAttackSpinBox->setValue(double(slot.attack));
	m_ui.CompressEQAttackSpinBox->blockSignals(false);

	m_ui.CompressEQReleaseSpinBox->blockSignals(true);
	m_ui.CompressEQReleaseSpinBox->setValue(double(slot.release));
	m_ui.CompressEQReleaseSpinBox->blockSignals(false);

	m_ui.CompressEQLowFreqSpinBox->blockSignals(true);
	m_ui.CompressEQLowFreqSpinBox->setValue(double(slot.low.freq));
	m_ui.CompressEQLowFreqSpinBox->blockSignals(false);

	m_ui.CompressEQLowQSpinBox->blockSignals(true);
	m_ui.CompressEQLowQSpinBox->setValue(double(slot.low.q));
	m_ui.CompressEQLowQSpinBox->blockSignals(false);

	m_ui.CompressEQLowGainSpinBox->blockSignals(true);
	m_ui.CompressEQLowGainSpinBox->setValue(double(slot.low.gain));
	m_ui.CompressEQLowGainSpinBox->blockSignals(false);

	m_ui.CompressEQMidFreqSpinBox->blockSignals(true);
	m_ui.CompressEQMidFreqSpinBox->setValue(double(slot.mid.freq));
	m_ui.CompressEQMidFreqSpinBox->blockSignals(false);

	m_ui.CompressEQMidQSpinBox->blockSignals(true);
	m_ui.CompressEQMidQSpinBox->setValue(double(slot.mid.q));
	m_ui.CompressEQMidQSpinBox->blockSignals(false);

	m_ui.CompressEQMidGainSpinBox->blockSignals(true);
	m_ui.CompressEQMidGainSpinBox->setValue(double(slot.mid.gain));
	m_ui.CompressEQMidGainSpinBox->blockSignals(false);

	m_ui.CompressEQHighFreqSpinBox->blockSignals(true);
	m_ui.CompressEQHighFreqSpinBox->setValue(double(slot.high.freq));
	m_ui.CompressEQHighFreqSpinBox->blockSignals(false);

	m_ui.CompressEQHighQSpinBox->blockSignals(true);
	m_ui.CompressEQHighQSpinBox->setValue(double(slot.high.q));
	m_ui.CompressEQHighQSpinBox->blockSignals(false);

	m_ui.CompressEQHighGainSpinBox->blockSignals(true);
	m_ui.CompressEQHighGainSpinBox->setValue(double(slot.high.gain));
	m_ui.CompressEQHighGainSpinBox->blockSignals(false);

	stabilize();
}


// Append a new default item.
void synthv1widget_config::compressEQPresetAddItem (void)
{
	const QString& sName
		= m_ui.CompressEQPresetNameLineEdit->text();
	if (sName.isEmpty())
		return;

	synthv1_eq_preset slot;

	const int index = m_ui.CompressEQPresetListWidget->currentRow();
	if (index >= 0 && index < m_eq_presets.count()) {
		// copy current slot...
		slot = m_eq_presets.at(index);
		slot.name = sName;
	} else {
		// make default...
		compressEQPreset(slot, sName);
	}

	m_eq_presets.append(slot);

	compressEQPresetRefresh();

	m_ui.CompressEQPresetListWidget->setCurrentRow(m_eq_presets.count() - 1);

	compressEQPresetChanged();
}


// Remove the currently selected list row.
void synthv1widget_config::compressEQPresetDeleteItem (void)
{
	const int index = m_ui.CompressEQPresetListWidget->currentRow();
	if (index < 1 || index >= m_eq_presets.count())
		return;

	m_eq_presets.removeAt(index);

	// Adjust default if the deleted slot was or came before the default.
	if (m_iDefaultEQPreset == index)
		m_iDefaultEQPreset = 0;
	else if (m_iDefaultEQPreset > index)
		--m_iDefaultEQPreset;

	if (index >= m_eq_presets.count())
		m_ui.CompressEQPresetListWidget->setCurrentRow(index - 1);

	compressEQPresetRefresh();
	compressEQPresetCurrentChanged();
	compressEQPresetChanged();
}


// Mark (or unmark) the currently selected list row as the default EQ preset.
void synthv1widget_config::compressEQPresetDefaultItem (void)
{
	const int index = m_ui.CompressEQPresetListWidget->currentRow();
	if (index < 0 || index >= m_eq_presets.count())
		return;

	// Toggle: if already the default, clear to 0 (Off); otherwise set.
	m_iDefaultEQPreset = (m_iDefaultEQPreset == index ? 0 : index);

	compressEQPresetRefresh();
	compressEQPresetChanged();
}


// Write spinbox values back into the local copy for the current row.
void synthv1widget_config::compressEQPresetItemChanged (void)
{
	const int index = m_ui.CompressEQPresetListWidget->currentRow();
	if (index < 0 || index >= m_eq_presets.count())
		return;

	synthv1_eq_preset& slot = m_eq_presets[index];
	slot.attack    = float(m_ui.CompressEQAttackSpinBox->value());
	slot.release   = float(m_ui.CompressEQReleaseSpinBox->value());
	slot.low.freq  = float(m_ui.CompressEQLowFreqSpinBox->value());
	slot.low.q     = float(m_ui.CompressEQLowQSpinBox->value());
	slot.low.gain  = float(m_ui.CompressEQLowGainSpinBox->value());
	slot.mid.freq  = float(m_ui.CompressEQMidFreqSpinBox->value());
	slot.mid.q     = float(m_ui.CompressEQMidQSpinBox->value());
	slot.mid.gain  = float(m_ui.CompressEQMidGainSpinBox->value());
	slot.high.freq = float(m_ui.CompressEQHighFreqSpinBox->value());
	slot.high.q    = float(m_ui.CompressEQHighQSpinBox->value());
	slot.high.gain = float(m_ui.CompressEQHighGainSpinBox->value());

	compressEQPresetChanged();
}


// Mark dirty whenever any spinbox changes.
void synthv1widget_config::compressEQPresetChanged (void)
{
	++m_iDirtyEQPresets;

	stabilize();
}


// stabilizer.
void synthv1widget_config::stabilize (void)
{
	QTreeWidgetItem *pItem = m_ui.ControlsTreeWidget->currentItem();
	bool bEnabled = (m_pSynthUi && m_pSynthUi->controls() != nullptr);
	m_ui.ControlsAddItemToolButton->setEnabled(bEnabled);
	bEnabled = bEnabled && (pItem != nullptr);
	m_ui.ControlsEditToolButton->setEnabled(bEnabled);
	m_ui.ControlsDeleteToolButton->setEnabled(bEnabled);

	pItem = m_ui.ProgramsTreeWidget->currentItem();
	bEnabled = (m_pSynthUi && m_pSynthUi->programs() != nullptr && m_bPresets);
	m_ui.ProgramsPreviewCheckBox->setEnabled(
		bEnabled && m_ui.ProgramsEnabledCheckBox->isChecked());
	m_ui.ProgramsAddBankToolButton->setEnabled(bEnabled);
	m_ui.ProgramsAddItemToolButton->setEnabled(bEnabled);
	bEnabled = bEnabled && (pItem != nullptr);
	m_ui.ProgramsEditToolButton->setEnabled(bEnabled);
	m_ui.ProgramsDeleteToolButton->setEnabled(bEnabled);

	pItem = m_ui.PresetsTreeWidget->currentItem();
	bEnabled = m_bPresets;
	m_ui.PresetsExportToolButton->setEnabled(bEnabled);
	m_ui.PresetsPreviewCheckBox->setEnabled(bEnabled);
	bEnabled = bEnabled && (pItem != nullptr);
	m_ui.PresetsRenameToolButton->setEnabled(bEnabled);
	m_ui.PresetsRemoveToolButton->setEnabled(bEnabled);

	bEnabled = m_ui.TuningEnabledCheckBox->isChecked();
	const bool bTuningRefEnabled = bEnabled
		&& comboBoxCurrentItem(m_ui.TuningKeyMapFileComboBox).isEmpty();
	m_ui.TuningRefNoteTextLabel->setEnabled(bTuningRefEnabled);
	m_ui.TuningRefNoteComboBox->setEnabled(bTuningRefEnabled);
	m_ui.TuningRefPitchSpinBox->setEnabled(bTuningRefEnabled);
	m_ui.TuningRefNotePushButton->setEnabled(bTuningRefEnabled);
	m_ui.TuningScaleFileTextLabel->setEnabled(bEnabled);
	m_ui.TuningScaleFileComboBox->setEnabled(bEnabled);
	m_ui.TuningScaleFileToolButton->setEnabled(bEnabled);
	m_ui.TuningKeyMapFileTextLabel->setEnabled(bEnabled);
	m_ui.TuningKeyMapFileComboBox->setEnabled(bEnabled);
	m_ui.TuningKeyMapFileToolButton->setEnabled(bEnabled);

	// EQ preset controls.
	const int iEQPreset
		= m_ui.CompressEQPresetListWidget->currentRow();
	const QString& sEQPreset
		= m_ui.CompressEQPresetNameLineEdit->text();
	bEnabled = (iEQPreset > 0 && iEQPreset < m_eq_presets.count());
	m_ui.CompressEQPresetAddToolButton->setEnabled(
		!sEQPreset.isEmpty() && compressEQPresetIndex(sEQPreset) < 0);
	m_ui.CompressEQPresetDeleteToolButton->setEnabled(bEnabled);
	m_ui.CompressEQPresetDefaultToolButton->setEnabled(
		iEQPreset >= 0 && m_iDefaultEQPreset != iEQPreset);
	m_ui.CompressEQAttackSpinBox->setEnabled(bEnabled);
	m_ui.CompressEQReleaseSpinBox->setEnabled(bEnabled);
	m_ui.CompressEQLowFreqSpinBox->setEnabled(bEnabled);
	m_ui.CompressEQLowQSpinBox->setEnabled(bEnabled);
	m_ui.CompressEQLowGainSpinBox->setEnabled(bEnabled);
	m_ui.CompressEQMidFreqSpinBox->setEnabled(bEnabled);
	m_ui.CompressEQMidQSpinBox->setEnabled(bEnabled);
	m_ui.CompressEQMidGainSpinBox->setEnabled(bEnabled);
	m_ui.CompressEQHighFreqSpinBox->setEnabled(bEnabled);
	m_ui.CompressEQHighQSpinBox->setEnabled(bEnabled);
	m_ui.CompressEQHighGainSpinBox->setEnabled(bEnabled);

	const bool bValid
		= (m_iDirtyCustom    > 0
		|| m_iDirtyTuning    > 0
		|| m_iDirtyControls  > 0
		|| m_iDirtyPrograms  > 0
		|| m_iDirtyPresets   > 0
		|| m_ui.PresetsTreeWidget->isDirtyPresets()
		|| m_iDirtyEQPresets > 0
		|| m_iDirtyOptions   > 0
		|| m_iLoadPreset     > 0);
	m_ui.DialogButtonBox->button(QDialogButtonBox::Ok)->setEnabled(bValid);
}


// dialog slots.
void synthv1widget_config::accept (void)
{
	if (m_pSynthUi == nullptr)
		return;

	synthv1_config *pConfig = synthv1_config::getInstance();
	if (pConfig == nullptr)
		return;

	synthv1widget *pParentWidget
		= qobject_cast<synthv1widget *> (parentWidget());
	if (pParentWidget == nullptr)
		return;

	if (m_iDirtyTuning > 0) {
		// Micro-tonal tuning settings...
		if (m_ui.TuningTabBar->currentIndex() == 0) {
			// Global (default) scope...
			pConfig->bTuningEnabled = m_ui.TuningEnabledCheckBox->isChecked();
			pConfig->iTuningRefNote = m_ui.TuningRefNoteComboBox->currentIndex();
			pConfig->fTuningRefPitch = float(m_ui.TuningRefPitchSpinBox->value());
			pConfig->sTuningScaleFile = comboBoxCurrentItem(m_ui.TuningScaleFileComboBox);
			pConfig->sTuningKeyMapFile = comboBoxCurrentItem(m_ui.TuningKeyMapFileComboBox);
		} else {
			m_pSynthUi->setTuningEnabled(
				m_ui.TuningEnabledCheckBox->isChecked());
			m_pSynthUi->setTuningRefNote(
				m_ui.TuningRefNoteComboBox->currentIndex());
			m_pSynthUi->setTuningRefPitch(
				float(m_ui.TuningRefPitchSpinBox->value()));
			m_pSynthUi->setTuningScaleFile(comboBoxCurrentItem(
				m_ui.TuningScaleFileComboBox).toUtf8().constData());
			m_pSynthUi->setTuningKeyMapFile(comboBoxCurrentItem(
				m_ui.TuningKeyMapFileComboBox).toUtf8().constData());
		}
		// Reset/update micro-tonal tuning...
		m_pSynthUi->resetTuning();
		// Save other conveniency options...
		saveComboBoxHistory(m_ui.TuningScaleFileComboBox);
		saveComboBoxHistory(m_ui.TuningKeyMapFileComboBox);
		// Reset dirty flag.
		m_iDirtyTuning = 0;
	}

	if (m_iDirtyControls > 0) {
		// Save controls...
		synthv1_controls *pControls = m_pSynthUi->controls();
		if (pControls) {
			m_ui.ControlsTreeWidget->saveControls(pControls);
			pConfig->saveControls(pControls);
			// Reset dirty flag.
			m_iDirtyControls = 0;
		}
	}

	if (m_iDirtyPrograms > 0) {
		// Save programs...
		synthv1_programs *pPrograms = m_pSynthUi->programs();
		if (pPrograms) {
			m_ui.ProgramsTreeWidget->savePrograms(pPrograms);
			pConfig->savePrograms(pPrograms);
			// Reset dirty flag.
			m_iDirtyPrograms = 0;
		}
	}

	if (m_iDirtyEQPresets > 0) {
		// Save Compress/EQ presets...
		m_eq_presets.removeAt(0); // remove legacy slot.
		pConfig->eq_presets = m_eq_presets;
		pConfig->iDefaultEQPreset = m_iDefaultEQPreset;
		pConfig->saveEQPresets();
		// Reset compress/EQ live settings...
		if (m_pSynthUi->compressEQPreset() > 0)
			m_pSynthUi->setCompressEQPreset(m_iDefaultEQPreset + 1);
		// Reset dirty flag.
		m_iDirtyEQPresets = 0;
	}

	if (m_iDirtyPresets > 0 || m_ui.PresetsTreeWidget->isDirtyPresets()) {
		// Save presets...
		synthv1_presets *pPresets = &(pConfig->presets);
		if (pPresets) {
			m_ui.PresetsTreeWidget->savePresets(pPresets);
			m_ui.PresetsTreeWidget->setDirtyPresets(false);
			// Update main preset selector.
			pParentWidget->loadPresets();
			// Sync to disk.
			pConfig->savePresets();
			// Reset dirty flag.
			m_iDirtyPresets = 0;
		}
	}

	int iNeedRestart = 0;

	if (m_iDirtyCustom > 0) {
		if (!m_pSynthUi->isPlugin()) {
			const QString sOldCustomStyleTheme = pConfig->sCustomStyleTheme;
			if (m_ui.CustomStyleThemeComboBox->currentIndex() > 0)
				pConfig->sCustomStyleTheme = m_ui.CustomStyleThemeComboBox->currentText();
			else
				pConfig->sCustomStyleTheme.clear();
			if (pConfig->sCustomStyleTheme != sOldCustomStyleTheme) {
				if (pConfig->sCustomStyleTheme.isEmpty()) {
					++iNeedRestart;
				} else {
					QApplication::setStyle(
						QStyleFactory::create(pConfig->sCustomStyleTheme));
				}
			}
		}
		const QString sOldCustomColorTheme = pConfig->sCustomColorTheme;
		if (m_ui.CustomColorThemeComboBox->currentIndex() > 0)
			pConfig->sCustomColorTheme = m_ui.CustomColorThemeComboBox->currentText();
		else
			pConfig->sCustomColorTheme.clear();
		if (pConfig->sCustomColorTheme != sOldCustomColorTheme) {
			if (pConfig->sCustomColorTheme.isEmpty()) {
				++iNeedRestart;
			} else {
				QPalette pal;
				if (synthv1widget_palette::namedPalette(
						pConfig, pConfig->sCustomColorTheme, pal))
					pParentWidget->setPalette(pal);
			}
		}
		// Reset dirty flag.
		m_iDirtyCustom = 0;
	}

	if (m_iDirtyOptions > 0) {
		// Save options...
		pConfig->bPresetsPreview = m_ui.PresetsPreviewCheckBox->isChecked();
		pConfig->bProgramsPreview = m_ui.ProgramsPreviewCheckBox->isChecked();
		pConfig->bUseNativeDialogs = m_ui.UseNativeDialogsCheckBox->isChecked();
		pConfig->bDontUseNativeDialogs = !pConfig->bUseNativeDialogs;
		pConfig->fRandomizePercent = float(m_ui.RandomizePercentSpinBox->value());
		const int iOldKnobDialMode = pConfig->iKnobDialMode;
		const int iOldKnobEditMode = pConfig->iKnobEditMode;
		pConfig->iKnobDialMode = m_ui.KnobDialModeComboBox->currentIndex();
		pConfig->iKnobEditMode = m_ui.KnobEditModeComboBox->currentIndex();
		if (pConfig->iKnobDialMode != iOldKnobDialMode ||
			pConfig->iKnobEditMode != iOldKnobEditMode) {
			pParentWidget->updateConfig();
		}
		// Reset dirty flag.
		m_iDirtyOptions = 0;
	}

	// Show restart message if needed...
	if (iNeedRestart > 0) {
		QMessageBox::information(this,
			tr("Information"),
			tr("Some settings may be only effective\n"
			"next time you start this application."));
	}

	// Just go with dialog acceptance.
	QDialog::accept();
}


void synthv1widget_config::reject (void)
{
	bool bReject = true;

	// Check if there's any pending changes...
	if (m_iDirtyCustom    > 0 ||
		m_iDirtyTuning    > 0 ||
		m_iDirtyControls  > 0 ||
		m_iDirtyPrograms  > 0 ||
		m_iDirtyPresets   > 0 ||
		m_ui.PresetsTreeWidget->isDirtyPresets() ||
		m_iDirtyEQPresets > 0 ||
		m_iDirtyOptions   > 0 ||
		m_iLoadPreset     > 0) {
		QMessageBox::StandardButtons buttons
			= QMessageBox::Discard | QMessageBox::Cancel;
		if (m_ui.DialogButtonBox->button(QDialogButtonBox::Ok)->isEnabled())
			buttons |= QMessageBox::Apply;
		switch (QMessageBox::warning(this,
			tr("Warning"),
			tr("Some settings have been changed.\n\n"
			"Do you want to apply the changes?"),
			buttons)) {
		case QMessageBox::Apply:
			accept();
			return;
		case QMessageBox::Discard:
			break;
		default: // Cancel.
			bReject = false;
		}
	}

	if (bReject && m_iLoadPreset > 0)
		loadPreset(m_sSavePreset);

	if (bReject)
		QDialog::reject();
}


// Custom color palette theme manager.
void synthv1widget_config::editCustomColorThemes (void)
{
	synthv1_config *pConfig = synthv1_config::getInstance();
	if (pConfig == nullptr)
		return;

	synthv1widget_palette form(this);
	form.setSettings(pConfig);

	QString sCustomColorTheme;
	int iDirtyCustomColorTheme = 0;

	const int iCustomColorTheme
		= m_ui.CustomColorThemeComboBox->currentIndex();
	if (iCustomColorTheme > 0) {
		sCustomColorTheme = m_ui.CustomColorThemeComboBox->itemText(iCustomColorTheme);
		form.setPaletteName(sCustomColorTheme);
	}

	if (form.exec() == QDialog::Accepted) {
		sCustomColorTheme = form.paletteName();
		++iDirtyCustomColorTheme;
	}

	if (iDirtyCustomColorTheme > 0 || form.isDirty()) {
		resetCustomColorThemes(sCustomColorTheme);
		if (!sCustomColorTheme.isEmpty()) {
			customColorThemeChanged(
				m_ui.CustomColorThemeComboBox->findText(sCustomColorTheme));
		}
	}
}


void synthv1widget_config::customColorThemeChanged ( int iCustomColorIndex )
{
	synthv1_config *pConfig = synthv1_config::getInstance();
	if (pConfig == nullptr)
		return;

	QString sCustomColorTheme;
	if (iCustomColorIndex > 0)
		sCustomColorTheme = m_ui.CustomColorThemeComboBox->currentText();
	else
		sCustomColorTheme = pConfig->sCustomColorTheme;
	if (!sCustomColorTheme.isEmpty()) {
		QPalette pal;
		if (synthv1widget_palette::namedPalette(
				pConfig, sCustomColorTheme, pal)) {
			m_ui.CustomPreviewFrame->setPalette(pal);
		}
	}

	customChanged();
}


void synthv1widget_config::customStyleThemeChanged ( int iCustomStyleIndex )
{
	synthv1_config *pConfig = synthv1_config::getInstance();
	if (pConfig == nullptr)
		return;

	QString sCustomStyleTheme;
	if (iCustomStyleIndex > 0)
		sCustomStyleTheme = m_ui.CustomStyleThemeComboBox->currentText();
	else
		sCustomStyleTheme = pConfig->sCustomStyleTheme;
	if (!sCustomStyleTheme.isEmpty()) {
		if (m_pStyle)
			delete m_pStyle;
		m_pStyle = QStyleFactory::create(sCustomStyleTheme);
		m_ui.CustomPreviewWidget->setStyle(m_pStyle);
		const QList<QWidget *>& widgets
			= m_ui.CustomPreviewWidget->findChildren<QWidget *>();
		foreach (QWidget *widget, widgets)
			widget->setStyle(m_pStyle);
	}

	customChanged();
}


// Custom color palette themes settler.
void synthv1widget_config::resetCustomColorThemes (
	const QString& sCustomColorTheme )
{
	m_ui.CustomColorThemeComboBox->clear();
	m_ui.CustomColorThemeComboBox->addItem(
		tr(g_pszDefName));
	synthv1_config *pConfig = synthv1_config::getInstance();
	if (pConfig) m_ui.CustomColorThemeComboBox->addItems(
		synthv1widget_palette::namedPaletteList(pConfig));

	int iCustomColorTheme = 0;
	if (!sCustomColorTheme.isEmpty()) {
		iCustomColorTheme = m_ui.CustomColorThemeComboBox->findText(
			sCustomColorTheme);
		if (iCustomColorTheme < 0)
			iCustomColorTheme = 0;
	}
	m_ui.CustomColorThemeComboBox->setCurrentIndex(iCustomColorTheme);
}


// Custom widget style themes settler.
void synthv1widget_config::resetCustomStyleThemes (
	const QString& sCustomStyleTheme )
{
	m_ui.CustomStyleThemeComboBox->clear();
	m_ui.CustomStyleThemeComboBox->addItem(
		tr(g_pszDefName));
	m_ui.CustomStyleThemeComboBox->addItems(
		QStyleFactory::keys());

	int iCustomStyleTheme = 0;
	if (!sCustomStyleTheme.isEmpty()
		&& m_pSynthUi && !m_pSynthUi->isPlugin()) {
		iCustomStyleTheme = m_ui.CustomStyleThemeComboBox->findText(
			sCustomStyleTheme);
		if (iCustomStyleTheme < 0)
			iCustomStyleTheme = 0;
	}
	m_ui.CustomStyleThemeComboBox->setCurrentIndex(iCustomStyleTheme);
}


// Combo box history persistence helper implementation.
void synthv1widget_config::loadComboBoxHistory ( QComboBox *pComboBox )
{
	synthv1_config *pConfig = synthv1_config::getInstance();
	if (pConfig == nullptr)
		return;

	// Load combobox list from configuration settings file...
	const bool bBlockSignals = pComboBox->blockSignals(true);
	pConfig->beginGroup("/History");
	const QStringList& history
		= pConfig->value('/' + pComboBox->objectName()).toStringList();
	QStringListIterator iter(history);
	while (iter.hasNext()) {
		const QFileInfo info(iter.next());
		if (info.exists() && info.isReadable()) {
			const QString& sPath = info.canonicalFilePath();
			pComboBox->insertItem(0, info.fileName(), sPath);
		}
	}
	pConfig->endGroup();
	pComboBox->blockSignals(bBlockSignals);
}


void synthv1widget_config::saveComboBoxHistory ( QComboBox *pComboBox )
{
	synthv1_config *pConfig = synthv1_config::getInstance();
	if (pConfig == nullptr)
		return;

	// Save combobox list to configuration settings file...
	const bool bBlockSignals = pComboBox->blockSignals(true);
	pConfig->beginGroup("/History");
	QStringList history;
	const int iCount = pComboBox->count();
	for (int i = 0; i < iCount; ++i) {
		const QString& sData = pComboBox->itemData(i).toString();
		if (!sData.isEmpty())
			history.prepend(sData);
	}
	pConfig->setValue('/' + pComboBox->objectName(), history);
	pConfig->endGroup();
	pComboBox->blockSignals(bBlockSignals);
}


// Combo box settter/gettter helper prototypes.
bool synthv1widget_config::setComboBoxCurrentItem (
	QComboBox *pComboBox, const QFileInfo& info )
{
	const bool bBlockSignals = pComboBox->blockSignals(true);
	const bool bResult = info.exists() && info.isReadable();
	if (bResult) {
		const QString& sData = info.canonicalFilePath();
		int iIndex = pComboBox->findData(sData);
		if (iIndex < 0) {
			pComboBox->insertItem(0, info.fileName(), sData);
			iIndex = 0;
		}
		pComboBox->setCurrentIndex(iIndex);
		pComboBox->setToolTip(sData);
	} else {
		pComboBox->setCurrentIndex(pComboBox->count() - 1);
	//	pComboBox->setToolTip(pComboBox->currentText());
	}
	pComboBox->blockSignals(bBlockSignals);

	return bResult;
}


QString synthv1widget_config::comboBoxCurrentItem ( QComboBox *pComboBox )
{
	QString sData;

	const int iIndex = pComboBox->currentIndex();
	if (iIndex >= 0)
		sData = pComboBox->itemData(iIndex).toString();

	return sData;
}


// Programs/preset preview stuff...
void synthv1widget_config::loadPreset ( const QString& sPreset )
{
	if (sPreset.isEmpty())
		return;

	synthv1_config *pConfig = synthv1_config::getInstance();
	if (pConfig == nullptr)
		return;

	const QString& sPresetFile
		= pConfig->presetFile(sPreset);
	if (sPresetFile.isEmpty())
		return;

	synthv1widget *pParentWidget
		= qobject_cast<synthv1widget *> (parentWidget());
	if (pParentWidget && pParentWidget->loadPreset(sPreset, sPresetFile)) {
		if (++m_iLoadPreset == 1)
			m_sSavePreset = pConfig->sPreset;
		pConfig->sPreset = sPreset;
	}
}


// end of synthv1widget_config.cpp
