// SPDX-License-Identifier: GPL-2.0-or-later
#include "win11colorfilters.h"

#include "effect/effecthandler.h"
#include "opengl/glshader.h"

#include <KConfigGroup>
#include <KGlobalAccel>
#include <KLocalizedString>
#include <KSharedConfig>

#include <QAction>
#include <QLoggingCategory>
#include <QMatrix3x3>

Q_LOGGING_CATEGORY(KWIN_WIN11_COLORFILTERS, "kwin_effect_win11colorfilters", QtWarningMsg)

static void ensureResources()
{
    Q_INIT_RESOURCE(win11colorfilters);
}

namespace KWin
{

namespace
{

constexpr const char *kConfigGroup = "Effect-win11colorfilters";
constexpr const char *kShaderPath = ":/effects/win11colorfilters/shaders/colorfilter.frag";

QMatrix3x3 toQMatrix3x3(const cb::Mat3 &src)
{
    QMatrix3x3 dst;
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c) {
            dst(r, c) = src.m[r][c];
        }
    }
    return dst;
}

} // namespace

Win11ColorFiltersEffect::Win11ColorFiltersEffect()
    : OffscreenEffect()
{
    ensureResources();

    auto *toggleAction = new QAction(this);
    toggleAction->setAutoRepeat(false);
    toggleAction->setObjectName(QStringLiteral("ToggleWin11ColorFilters"));
    toggleAction->setText(i18n("Toggle Win11 Color Filters"));
    KGlobalAccel::self()->setGlobalShortcut(toggleAction, QKeySequence(Qt::META | Qt::CTRL | Qt::Key_C));
    connect(toggleAction, &QAction::triggered, this, &Win11ColorFiltersEffect::toggleEnabled);

    readConfig();
    reloadEffect();
}

Win11ColorFiltersEffect::~Win11ColorFiltersEffect()
{
    clearWindows();
}

bool Win11ColorFiltersEffect::supported()
{
    return effects->isOpenGLCompositing();
}

void Win11ColorFiltersEffect::readConfig()
{
    auto config = KSharedConfig::openConfig(QStringLiteral("kwinrc"));
    config->reparseConfiguration();
    const KConfigGroup group = config->group(QString::fromLatin1(kConfigGroup));

    m_enabled = group.readEntry(QStringLiteral("Enabled"), true);
    m_applyInSrgb = group.readEntry(QStringLiteral("ApplyInSrgb"), false);
    const int modeVal = group.readEntry(QStringLiteral("FilterMode"), static_cast<int>(cb::FilterMode::Standard));
    m_mode = (modeVal >= 0 && modeVal <= 3) ? static_cast<cb::FilterMode>(modeVal) : cb::FilterMode::Standard;

    const int typeVal = group.readEntry(QStringLiteral("FilterType"), static_cast<int>(cb::FilterType::Tritanopia));
    m_type = (typeVal >= 0 && typeVal <= 2) ? static_cast<cb::FilterType>(typeVal) : cb::FilterType::Tritanopia;

    m_intensity = cb::ClampPercent(group.readEntry(QStringLiteral("Intensity"), cb::kDefaultIntensity));
    m_colorBoost = cb::ClampPercent(group.readEntry(QStringLiteral("ColorBoost"), cb::kDefaultColorBoost));
}

void Win11ColorFiltersEffect::writeEnabledToConfig()
{
    auto config = KSharedConfig::openConfig(QStringLiteral("kwinrc"));
    KConfigGroup group = config->group(QString::fromLatin1(kConfigGroup));
    group.writeEntry(QStringLiteral("Enabled"), m_enabled);
    group.sync();
}

void Win11ColorFiltersEffect::clearWindows()
{
    disconnect(effects, &EffectsHandler::windowDeleted, this, &Win11ColorFiltersEffect::slotWindowDeleted);
    disconnect(effects, &EffectsHandler::windowAdded, this, &Win11ColorFiltersEffect::applyToWindow);

    for (EffectWindow *w : m_windows) {
        unredirect(w);
    }
    m_windows.clear();
}

void Win11ColorFiltersEffect::reloadEffect()
{
    clearWindows();

    if (!m_enabled || (m_intensity == 0 && m_colorBoost == 0)) {
        effects->addRepaintFull();
        return;
    }

    const cb::Mat3 colMat = cb::ComputeFilterMatrix3x3(m_type, m_intensity, m_colorBoost, m_mode);
    const QMatrix3x3 qMat = toQMatrix3x3(colMat);

#if defined(KWIN_COLORFILTER_USE_SHADER_INFO) && KWIN_COLORFILTER_USE_SHADER_INFO
    m_shader = {};
    m_shader.m_traits = ShaderTrait::MapTexture;
    m_shader.m_path = QString::fromLatin1(kShaderPath);
    m_shader.m_floatUniforms[QByteArrayLiteral("applyInSrgb")] = m_applyInSrgb ? 1.0f : 0.0f;
    m_shader.m_matrix3x3Uniforms[QByteArrayLiteral("colorMatrix")] = qMat;
#else
    m_shader = ShaderManager::instance()->generateShaderFromFile(
        ShaderTrait::MapTexture, QString(), QString::fromLatin1(kShaderPath));
    if (!m_shader) {
        qCCritical(KWIN_WIN11_COLORFILTERS) << "Failed to compile shader:" << kShaderPath;
        return;
    }
    ShaderBinder binder{m_shader.get()};
    m_shader->setUniform("applyInSrgb", m_applyInSrgb ? 1.0f : 0.0f);
    m_shader->setUniform("colorMatrix", qMat);
#endif

    for (const auto windows = effects->stackingOrder(); EffectWindow *w : windows) {
        applyToWindow(w);
    }
    effects->addRepaintFull();

    connect(effects, &EffectsHandler::windowDeleted, this, &Win11ColorFiltersEffect::slotWindowDeleted);
    connect(effects, &EffectsHandler::windowAdded, this, &Win11ColorFiltersEffect::applyToWindow);
}

void Win11ColorFiltersEffect::applyToWindow(EffectWindow *w)
{
    if (!w || w->isDeleted() || m_windows.contains(w)) {
        return;
    }

    redirect(w);
#if defined(KWIN_COLORFILTER_USE_SHADER_INFO) && KWIN_COLORFILTER_USE_SHADER_INFO
    setShader(w, &m_shader);
#else
    if (!m_shader) {
        unredirect(w);
        return;
    }
    setShader(w, m_shader.get());
#endif
    m_windows.insert(w);
}

void Win11ColorFiltersEffect::slotWindowDeleted(EffectWindow *w)
{
    m_windows.erase(w);
}

void Win11ColorFiltersEffect::toggleEnabled()
{
    m_enabled = !m_enabled;
    writeEnabledToConfig();
    reloadEffect();
}

bool Win11ColorFiltersEffect::isActive() const
{
    return !m_windows.empty();
}

bool Win11ColorFiltersEffect::provides(Feature feature)
{
    return feature == Contrast;
}

void Win11ColorFiltersEffect::reconfigure(ReconfigureFlags flags)
{
    if (flags != Effect::ReconfigureAll) {
        return;
    }

    const bool oldEnabled = m_enabled;
    const bool oldApplyInSrgb = m_applyInSrgb;
    const cb::FilterMode oldMode = m_mode;
    const cb::FilterType oldType = m_type;
    const int oldIntensity = m_intensity;
    const int oldBoost = m_colorBoost;

    readConfig();

    if (oldEnabled == m_enabled && oldApplyInSrgb == m_applyInSrgb && oldMode == m_mode &&
        oldType == m_type && oldIntensity == m_intensity && oldBoost == m_colorBoost) {
        return;
    }

    reloadEffect();
}

int Win11ColorFiltersEffect::requestedEffectChainPosition() const
{
    return 98;
}

} // namespace KWin

#include "moc_win11colorfilters.cpp"
