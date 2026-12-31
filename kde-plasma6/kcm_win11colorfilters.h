// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <KCModule>

class QButtonGroup;
class QCheckBox;
class QComboBox;
class QLabel;
class QRadioButton;
class QSlider;
class QWidget;

namespace KWin
{

class ColorSwatchPreview;

class Win11ColorFiltersConfig : public KCModule
{
    Q_OBJECT

public:
    explicit Win11ColorFiltersConfig(QObject *parent, const KPluginMetaData &data);
    ~Win11ColorFiltersConfig() override = default;

    void load() override;
    void save() override;
    void defaults() override;

private Q_SLOTS:
    void onSettingChanged();
    void onResetSliders();

private:
    void updateReadoutsAndPreview();

    QCheckBox *m_chkEnabled = nullptr;
    QCheckBox *m_chkSrgb = nullptr;
    QComboBox *m_comboMode = nullptr;
    QButtonGroup *m_typeGroup = nullptr;
    QRadioButton *m_radDeut = nullptr;
    QRadioButton *m_radProt = nullptr;
    QRadioButton *m_radTrit = nullptr;
    QSlider *m_sliderIntensity = nullptr;
    QLabel *m_lblIntensityVal = nullptr;
    QSlider *m_sliderBoost = nullptr;
    QLabel *m_lblBoostVal = nullptr;
    ColorSwatchPreview *m_preview = nullptr;
};

} // namespace KWin
