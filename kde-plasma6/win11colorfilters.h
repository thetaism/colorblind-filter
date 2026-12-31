// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <memory>
#include <unordered_set>

#include "effect/offscreeneffect.h"
#include "opengl/glshadermanager.h"

#include "color_math.h"

namespace KWin
{

class Win11ColorFiltersEffect : public OffscreenEffect
{
    Q_OBJECT

public:
    explicit Win11ColorFiltersEffect();
    ~Win11ColorFiltersEffect() override;

    bool isActive() const override;
    bool provides(Feature feature) override;
    void reconfigure(ReconfigureFlags flags) override;
    int requestedEffectChainPosition() const override;

    static bool supported();

public Q_SLOTS:
    void toggleEnabled();
    void slotWindowDeleted(KWin::EffectWindow *w);

private Q_SLOTS:
    void applyToWindow(KWin::EffectWindow *w);

private:
    void readConfig();
    void writeEnabledToConfig();
    void reloadEffect();
    void clearWindows();

    bool m_enabled = true;
    bool m_applyInSrgb = false;
    cb::FilterMode m_mode = cb::FilterMode::Standard;
    cb::FilterType m_type = cb::FilterType::Tritanopia;
    int m_intensity = cb::kDefaultIntensity;
    int m_colorBoost = cb::kDefaultColorBoost;

    std::unordered_set<KWin::EffectWindow *> m_windows;

#if defined(KWIN_COLORFILTER_USE_SHADER_INFO) && KWIN_COLORFILTER_USE_SHADER_INFO
    FragmentShaderInfo m_shader;
#else
    std::unique_ptr<GLShader> m_shader;
#endif
};

} // namespace KWin
