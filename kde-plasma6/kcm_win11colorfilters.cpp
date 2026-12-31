// SPDX-License-Identifier: GPL-2.0-or-later
#include "kcm_win11colorfilters.h"

#include "color_math.h"

#include <KConfigGroup>
#include <KLocalizedString>
#include <KPluginFactory>
#include <KSharedConfig>

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QRadioButton>
#include <QSlider>
#include <QVBoxLayout>
#include <QWidget>

namespace KWin
{

namespace
{

constexpr const char *kConfigGroup = "Effect-win11colorfilters";

} // namespace

class ColorSwatchPreview : public QWidget
{
public:
    explicit ColorSwatchPreview(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setMinimumHeight(28);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

    void setFilter(cb::FilterMode mode, cb::FilterType type, int intensity, int colorBoost, bool enabled)
    {
        m_mode = mode;
        m_type = type;
        m_intensity = intensity;
        m_colorBoost = colorBoost;
        m_enabled = enabled;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        static constexpr int kSwatches[][3] = {
            {217, 56, 48},   // Red
            {235, 118, 42},  // Orange
            {236, 200, 52},  // Yellow
            {118, 178, 56},  // Olive
            {48, 168, 86},   // Green
            {42, 168, 162},  // Teal
            {44, 118, 224},  // Blue
            {132, 74, 212},  // Purple
            {218, 114, 164}, // Pink
            {136, 86, 44},   // Brown
        };
        constexpr int count = static_cast<int>(sizeof(kSwatches) / sizeof(kSwatches[0]));

        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        const int gap = 4;
        const int swatchW = qMax(1, (width() - gap * (count - 1)) / count);
        const cb::Mat3 mat = m_enabled
            ? cb::ComputeFilterMatrix3x3(m_type, m_intensity, m_colorBoost, m_mode)
            : cb::ComputeFilterMatrix3x3(m_type, 0, 0, m_mode);

        for (int i = 0; i < count; ++i) {
            float r = kSwatches[i][0] / 255.0f;
            float g = kSwatches[i][1] / 255.0f;
            float b = kSwatches[i][2] / 255.0f;
            cb::ApplyMatrix3x3(mat, r, g, b, r, g, b, true);

            const int x = i * (swatchW + gap);
            const int w = (i == count - 1) ? (width() - x) : swatchW;
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(qRound(r * 255.0f), qRound(g * 255.0f), qRound(b * 255.0f)));
            p.drawRoundedRect(QRect(x, 0, w, height()), 4, 4);
        }
    }

private:
    cb::FilterMode m_mode = cb::FilterMode::Standard;
    cb::FilterType m_type = cb::FilterType::Tritanopia;
    int m_intensity = cb::kDefaultIntensity;
    int m_colorBoost = cb::kDefaultColorBoost;
    bool m_enabled = true;
};

Win11ColorFiltersConfig::Win11ColorFiltersConfig(QObject *parent, const KPluginMetaData &data)
    : KCModule(parent, data)
{
    auto *rootLayout = new QVBoxLayout(widget());
    rootLayout->setSpacing(12);

    m_chkEnabled = new QCheckBox(i18n("Enable color filter (toggle anytime with Meta + Ctrl + C)"), widget());
    rootLayout->addWidget(m_chkEnabled);

    auto *group = new QGroupBox(i18n("Color Filter Settings"), widget());
    auto *groupLayout = new QVBoxLayout(group);
    groupLayout->setSpacing(10);

    auto *modeRow = new QHBoxLayout();
    modeRow->addWidget(new QLabel(i18n("Filter mode:"), group));
    m_comboMode = new QComboBox(group);
    m_comboMode->addItem(i18n("Standard (Daltonize)"), static_cast<int>(cb::FilterMode::Standard));
    m_comboMode->addItem(i18n("GNOME: Correction (G-dH)"), static_cast<int>(cb::FilterMode::GnomeCorrection));
    m_comboMode->addItem(i18n("GNOME: High Contrast (G-dH)"), static_cast<int>(cb::FilterMode::GnomeHighContrast));
    m_comboMode->addItem(i18n("GNOME: Simulation (G-dH)"), static_cast<int>(cb::FilterMode::GnomeSimulation));
    modeRow->addWidget(m_comboMode, 1);
    groupLayout->addLayout(modeRow);

    m_typeGroup = new QButtonGroup(group);
    m_radDeut = new QRadioButton(i18n("Deuteranopia (Red-green, green weak)"), group);
    m_radProt = new QRadioButton(i18n("Protanopia (Red-green, red weak)"), group);
    m_radTrit = new QRadioButton(i18n("Tritanopia (Blue-yellow)"), group);
    m_typeGroup->addButton(m_radDeut, static_cast<int>(cb::FilterType::Deuteranopia));
    m_typeGroup->addButton(m_radProt, static_cast<int>(cb::FilterType::Protanopia));
    m_typeGroup->addButton(m_radTrit, static_cast<int>(cb::FilterType::Tritanopia));
    groupLayout->addWidget(m_radDeut);
    groupLayout->addWidget(m_radProt);
    groupLayout->addWidget(m_radTrit);

    auto *sliderForm = new QFormLayout();
    sliderForm->setHorizontalSpacing(12);

    auto *intRow = new QHBoxLayout();
    m_sliderIntensity = new QSlider(Qt::Horizontal, group);
    m_sliderIntensity->setRange(0, 100);
    m_sliderIntensity->setTickPosition(QSlider::TicksBelow);
    m_sliderIntensity->setTickInterval(25);
    m_lblIntensityVal = new QLabel(QStringLiteral("100%"), group);
    m_lblIntensityVal->setMinimumWidth(42);
    m_lblIntensityVal->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    intRow->addWidget(m_sliderIntensity, 1);
    intRow->addWidget(m_lblIntensityVal);
    sliderForm->addRow(i18n("Intensity:"), intRow);

    auto *boostRow = new QHBoxLayout();
    m_sliderBoost = new QSlider(Qt::Horizontal, group);
    m_sliderBoost->setRange(0, 100);
    m_sliderBoost->setTickPosition(QSlider::TicksBelow);
    m_sliderBoost->setTickInterval(25);
    m_lblBoostVal = new QLabel(QStringLiteral("50%"), group);
    m_lblBoostVal->setMinimumWidth(42);
    m_lblBoostVal->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    boostRow->addWidget(m_sliderBoost, 1);
    boostRow->addWidget(m_lblBoostVal);
    sliderForm->addRow(i18n("Color boost:"), boostRow);

    groupLayout->addLayout(sliderForm);

    m_chkSrgb = new QCheckBox(
        i18n("Apply in gamma-encoded sRGB space (matches GNOME extension; clamps HDR above SDR white)"),
        group);
    groupLayout->addWidget(m_chkSrgb);

    auto *previewRow = new QHBoxLayout();
    previewRow->addWidget(new QLabel(i18n("Preview:"), group));
    m_preview = new ColorSwatchPreview(group);
    previewRow->addWidget(m_preview, 1);
    auto *btnReset = new QPushButton(i18n("Reset sliders"), group);
    previewRow->addWidget(btnReset);
    groupLayout->addLayout(previewRow);

    rootLayout->addWidget(group);
    rootLayout->addStretch(1);

    connect(m_chkEnabled, &QCheckBox::toggled, this, &Win11ColorFiltersConfig::onSettingChanged);
    connect(m_chkSrgb, &QCheckBox::toggled, this, &Win11ColorFiltersConfig::onSettingChanged);
    connect(m_comboMode, qOverload<int>(&QComboBox::currentIndexChanged), this, &Win11ColorFiltersConfig::onSettingChanged);
    connect(m_typeGroup, &QButtonGroup::idToggled, this, [this](int, bool checked) {
        if (checked) {
            onSettingChanged();
        }
    });
    connect(m_sliderIntensity, &QSlider::valueChanged, this, &Win11ColorFiltersConfig::onSettingChanged);
    connect(m_sliderBoost, &QSlider::valueChanged, this, &Win11ColorFiltersConfig::onSettingChanged);
    connect(btnReset, &QPushButton::clicked, this, &Win11ColorFiltersConfig::onResetSliders);
}

void Win11ColorFiltersConfig::load()
{
    auto config = KSharedConfig::openConfig(QStringLiteral("kwinrc"));
    config->reparseConfiguration();
    const KConfigGroup group = config->group(QString::fromLatin1(kConfigGroup));

    const bool enabled = group.readEntry(QStringLiteral("Enabled"), true);
    const bool applyInSrgb = group.readEntry(QStringLiteral("ApplyInSrgb"), false);
    const int modeVal = group.readEntry(QStringLiteral("FilterMode"), static_cast<int>(cb::FilterMode::Standard));
    const int typeVal = group.readEntry(QStringLiteral("FilterType"), static_cast<int>(cb::FilterType::Tritanopia));
    const int intensity = cb::ClampPercent(group.readEntry(QStringLiteral("Intensity"), cb::kDefaultIntensity));
    const int colorBoost = cb::ClampPercent(group.readEntry(QStringLiteral("ColorBoost"), cb::kDefaultColorBoost));

    m_chkEnabled->blockSignals(true);
    m_chkSrgb->blockSignals(true);
    m_comboMode->blockSignals(true);
    m_typeGroup->blockSignals(true);
    m_sliderIntensity->blockSignals(true);
    m_sliderBoost->blockSignals(true);

    m_chkEnabled->setChecked(enabled);
    m_chkSrgb->setChecked(applyInSrgb);
    m_comboMode->setCurrentIndex((modeVal >= 0 && modeVal <= 3) ? modeVal : 0);
    if (auto *btn = m_typeGroup->button((typeVal >= 0 && typeVal <= 2) ? typeVal : 2)) {
        btn->setChecked(true);
    }
    m_sliderIntensity->setValue(intensity);
    m_sliderBoost->setValue(colorBoost);

    m_chkEnabled->blockSignals(false);
    m_chkSrgb->blockSignals(false);
    m_comboMode->blockSignals(false);
    m_typeGroup->blockSignals(false);
    m_sliderIntensity->blockSignals(false);
    m_sliderBoost->blockSignals(false);

    updateReadoutsAndPreview();
    setNeedsSave(false);
}

void Win11ColorFiltersConfig::save()
{
    auto config = KSharedConfig::openConfig(QStringLiteral("kwinrc"));
    KConfigGroup group = config->group(QString::fromLatin1(kConfigGroup));

    group.writeEntry(QStringLiteral("Enabled"), m_chkEnabled->isChecked());
    group.writeEntry(QStringLiteral("ApplyInSrgb"), m_chkSrgb->isChecked());
    group.writeEntry(QStringLiteral("FilterMode"), m_comboMode->currentIndex());
    group.writeEntry(QStringLiteral("FilterType"), m_typeGroup->checkedId());
    group.writeEntry(QStringLiteral("Intensity"), m_sliderIntensity->value());
    group.writeEntry(QStringLiteral("ColorBoost"), m_sliderBoost->value());
    group.sync();

    QDBusMessage msg = QDBusMessage::createMethodCall(
        QStringLiteral("org.kde.KWin"),
        QStringLiteral("/Effects"),
        QStringLiteral("org.kde.kwin.Effects"),
        QStringLiteral("reconfigureEffect"));
    msg << QStringLiteral("win11colorfilters");
    QDBusConnection::sessionBus().call(msg, QDBus::NoBlock);

    setNeedsSave(false);
}

void Win11ColorFiltersConfig::defaults()
{
    m_chkEnabled->setChecked(true);
    m_chkSrgb->setChecked(false);
    m_comboMode->setCurrentIndex(static_cast<int>(cb::FilterMode::Standard));
    m_radTrit->setChecked(true);
    m_sliderIntensity->setValue(cb::kDefaultIntensity);
    m_sliderBoost->setValue(cb::kDefaultColorBoost);
    updateReadoutsAndPreview();
    setNeedsSave(true);
}

void Win11ColorFiltersConfig::onSettingChanged()
{
    updateReadoutsAndPreview();
    setNeedsSave(true);
}

void Win11ColorFiltersConfig::onResetSliders()
{
    m_sliderIntensity->setValue(cb::kDefaultIntensity);
    m_sliderBoost->setValue(cb::kDefaultColorBoost);
    updateReadoutsAndPreview();
    setNeedsSave(true);
}

void Win11ColorFiltersConfig::updateReadoutsAndPreview()
{
    const int intensity = m_sliderIntensity->value();
    const int boost = m_sliderBoost->value();
    m_lblIntensityVal->setText(QStringLiteral("%1%").arg(intensity));
    m_lblBoostVal->setText(QStringLiteral("%1%").arg(boost));

    const auto mode = static_cast<cb::FilterMode>(qBound(0, m_comboMode->currentIndex(), 3));
    const auto type = static_cast<cb::FilterType>(qBound(0, m_typeGroup->checkedId(), 2));
    m_preview->setFilter(mode, type, intensity, boost, m_chkEnabled->isChecked());
}

} // namespace KWin

K_PLUGIN_CLASS_WITH_JSON(KWin::Win11ColorFiltersConfig, "kcm_metadata.json")

#include "kcm_win11colorfilters.moc"
