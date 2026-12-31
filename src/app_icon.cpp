#include "app_icon.h"

#ifdef _WIN32
#include <cmath>
#include <cstdint>
#include <vector>

namespace cb {

HICON CreateAppIcon(int size, bool active) {
    if (size < 16) size = 16;

    BITMAPV5HEADER bi{};
    bi.bV5Size        = sizeof(BITMAPV5HEADER);
    bi.bV5Width       = size;
    bi.bV5Height      = -size; // top-down
    bi.bV5Planes      = 1;
    bi.bV5BitCount    = 32;
    bi.bV5Compression = BI_BITFIELDS;
    bi.bV5RedMask     = 0x00FF0000;
    bi.bV5GreenMask   = 0x0000FF00;
    bi.bV5BlueMask    = 0x000000FF;
    bi.bV5AlphaMask   = 0xFF000000;

    HDC hdc = GetDC(nullptr);
    void* bits = nullptr;
    HBITMAP hColor = CreateDIBSection(hdc, reinterpret_cast<BITMAPINFO*>(&bi),
                                      DIB_RGB_COLORS, &bits, nullptr, 0);
    ReleaseDC(nullptr, hdc);
    if (!hColor || !bits) {
        if (hColor) DeleteObject(hColor);
        return nullptr;
    }

    auto* pixels = static_cast<uint32_t*>(bits);
    const float cx = (size - 1) * 0.5f;
    const float cy = (size - 1) * 0.5f;
    const float outerR = size * 0.46f;
    const float innerR = size * 0.19f;

    auto clampByte = [](float v) -> uint32_t {
        if (v < 0.0f) return 0;
        if (v > 255.0f) return 255;
        return static_cast<uint32_t>(v + 0.5f);
    };

    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const float dx = x - cx;
            const float dy = y - cy;
            const float dist = std::sqrt(dx * dx + dy * dy);

            float alpha = 0.0f;
            if (dist <= outerR + 0.75f && dist >= innerR - 0.75f) {
                const float outerA = (outerR + 0.75f - dist) / 1.5f;
                const float innerA = (dist - (innerR - 0.75f)) / 1.5f;
                alpha = outerA < innerA ? outerA : innerA;
                if (alpha < 0.0f) alpha = 0.0f;
                if (alpha > 1.0f) alpha = 1.0f;
            }

            float r = 130.0f, g = 138.0f, b = 148.0f;
            if (active) {
                // Three-sector spectrum ring (blue / coral / teal) reminiscent of color filters
                const float angle = std::atan2(dy, dx); // -pi..pi
                if (angle < -1.0471975f || angle >= 3.1415926f) {
                    r = 45.0f;  g = 156.0f; b = 255.0f; // Sky Blue
                } else if (angle < 1.0471975f) {
                    r = 255.0f; g = 107.0f; b = 87.0f;  // Coral Red
                } else {
                    r = 38.0f;  g = 201.0f; b = 151.0f; // Teal Green
                }
            }

            // Center dot when active for crisp visual state indication
            if (dist <= innerR * 0.58f) {
                const float dotA = ((innerR * 0.58f) - dist) / 1.0f;
                const float da = dotA < 0.0f ? 0.0f : (dotA > 1.0f ? 1.0f : dotA);
                if (da > alpha) alpha = da;
                if (active) {
                    r = 255.0f; g = 255.0f; b = 255.0f;
                } else {
                    r = 110.0f; g = 115.0f; b = 122.0f;
                }
            }

            const uint32_t a8 = clampByte(alpha * 255.0f);
            // Premultiplied BGRA works cleanly with CreateIconIndirect on Windows 10.
            const uint32_t r8 = clampByte(r * alpha);
            const uint32_t g8 = clampByte(g * alpha);
            const uint32_t b8 = clampByte(b * alpha);
            pixels[y * size + x] = (a8 << 24) | (r8 << 16) | (g8 << 8) | b8;
        }
    }

    const int maskStride = ((size + 15) / 16) * 2;
    std::vector<uint8_t> maskBits(maskStride * size, 0);
    HBITMAP hMask = CreateBitmap(size, size, 1, 1, maskBits.data());

    ICONINFO ii{};
    ii.fIcon    = TRUE;
    ii.hbmMask  = hMask;
    ii.hbmColor = hColor;
    HICON hIcon = CreateIconIndirect(&ii);

    DeleteObject(hColor);
    if (hMask) DeleteObject(hMask);
    return hIcon;
}

} // namespace cb
#endif // _WIN32
