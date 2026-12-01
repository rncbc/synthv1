// synthv1widget_config.h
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

#ifndef __synthv1widget_config_h
#define __synthv1widget_config_h

#include "synthv1_config.h"

#include <QDialog>
#include <QList>


// forward decls.
namespace Ui { class synthv1widget_config; }

class synthv1widget;
class synthv1_ui;

class QComboBox;
class QFileInfo;
class QStyle;


//----------------------------------------------------------------------------
// synthv1widget_config -- UI wrapper form.

class synthv1widget_config : public QDialog
{
	Q_OBJECT

public:

	// ctor.
	synthv1widget_config(synthv1widget *pParent, synthv1_ui *pSynthUi);

	// dtor.
	~synthv1widget_config();

	// UI instance accessors.
	synthv1_ui *ui_instance() const;

protected slots:

	// command slots.
	void controlsAddItem();
	void controlsEditItem();
	void controlsDeleteItem();

	void programsAddBankItem();
	void programsAddItem();
	void programsEditItem();
	void programsDeleteItem();

	void programsAddPresetItems();

	void presetsAddBankItem();
	void presetsAddItem();
	void presetsRenameItem();
	void presetsRemoveItem();

	void presetsImportItems();
	void presetsExportItems();

	// janitorial slots.
	void controlsCurrentChanged();
	void controlsContextMenuRequested(const QPoint&);

	void programsCurrentChanged();
	void programsActivated();
	void programsContextMenuRequested(const QPoint&);

	void presetsCurrentChanged();
	void presetsActivated();
	void presetsContextMenuRequested(const QPoint&);

	void controlsEnabled(bool);
	void programsEnabled(bool);

	void tuningTabChanged(int);
	void tuningRefNoteClicked();
	void tuningScaleFileClicked();
	void tuningKeyMapFileClicked();

	void compressEQPresetNameChanged(const QString& sName);
	void compressEQPresetCurrentChanged();
	void compressEQPresetAddItem();
	void compressEQPresetDeleteItem();
	void compressEQPresetDefaultItem();
	void compressEQPresetItemChanged();
	void compressEQPresetChanged();

	void customChanged();
	void tuningChanged();
	void controlsChanged();
	void programsChanged();
	void presetsChanged();
	void optionsChanged();

	void editCustomColorThemes();

	void customColorThemeChanged(int iCustomColorIndex);
	void customStyleThemeChanged(int iCustomStyleIndex);

	// dialog slots.
	void accept();
	void reject();

protected:

	// Compress/EQ preset helpers (not slots).
	void compressEQPresetRefresh();

	void compressEQPreset(synthv1_eq_preset& slot, const QString& sName) const;
	int compressEQPresetIndex(const QString& sName) const;

	// Custom color/style themes settlers.
	void resetCustomColorThemes(const QString& sCustomColorTheme);
	void resetCustomStyleThemes(const QString& sCustomColorTheme);

	// Combo box history persistence helper prototypes.
	void loadComboBoxHistory(QComboBox *pComboBox);
	void saveComboBoxHistory(QComboBox *pComboBox);

	// Combo box settter/gettter helper prototypes.
	bool setComboBoxCurrentItem(QComboBox *pComboBox, const QFileInfo& info);
	QString comboBoxCurrentItem(QComboBox *pComboBox);

	// Programs/preset preview stuff...
	void loadPreset(const QString& sPreset);

	// stabilizer.
	void stabilize();

private:

	// UI struct.
	Ui::synthv1widget_config *p_ui;
	Ui::synthv1widget_config& m_ui;

	// Instance reference.
	synthv1_ui *m_pSynthUi;

	// Custom style theme.
	QStyle *m_pStyle;

	// Dialog dirty flags.
	int m_iDirtyCustom;
	int m_iDirtyTuning;
	int m_iDirtyControls;
	int m_iDirtyPrograms;
	int m_iDirtyPresets;
	int m_iDirtyEQPresets;
	int m_iDirtyOptions;

	// Programs/preset related stuff...
	bool    m_bPresets;

	int		m_iLoadPreset;
	QString m_sSavePreset;

	// EQ presets — dialog-local copy.
	QList<synthv1_eq_preset> m_eq_presets;

	int m_iDefaultEQPreset;
};


#endif	// __synthv1widget_config_h

// end of synthv1widget_config.h
