#ifndef QOI_FORMAT_CODEC_QOI_H_
#define QOI_FORMAT_CODEC_QOI_H_

#include "utils.h"

#include <cstddef>
#include <cstdint>

constexpr uint8_t QOI_OP_INDEX_TAG = 0x00;
constexpr uint8_t QOI_OP_DIFF_TAG  = 0x40;
constexpr uint8_t QOI_OP_LUMA_TAG  = 0x80;
constexpr uint8_t QOI_OP_RUN_TAG   = 0xc0;
constexpr uint8_t QOI_OP_RGB_TAG   = 0xfe;
constexpr uint8_t QOI_OP_RGBA_TAG  = 0xff;
constexpr uint8_t QOI_PADDING[8] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u};
constexpr uint8_t QOI_MASK_2 = 0xc0;

/**
 * @brief encode the raw pixel data of an image to qoi format.
 *
 * @param[in] width image width in pixels
 * @param[in] height image height in pixels
 * @param[in] channels number of color channels, 3 = RGB, 4 = RGBA
 * @param[in] colorspace image color space, 0 = sRGB with linear alpha, 1 = all channels linear
 *
 * @return bool true if it is a valid qoi format image, false otherwise
 */
bool QoiEncode(uint32_t width, uint32_t height, uint8_t channels, uint8_t colorspace = 0);

/**
 * @brief decode the qoi format of an image to raw pixel data
 *
 * @param[out] width image width in pixels
 * @param[out] height image height in pixels
 * @param[out] channels number of color channels, 3 = RGB, 4 = RGBA
 * @param[out] colorspace image color space, 0 = sRGB with linear alpha, 1 = all channels linear
 *
 * @return bool true if it is a valid qoi format image, false otherwise
 */
bool QoiDecode(uint32_t &width, uint32_t &height, uint8_t &channels, uint8_t &colorspace);

namespace {

inline bool QoiReadByte(uint8_t &out) {
    std::cin.read(reinterpret_cast<char *>(&out), sizeof(out));
    return std::cin.gcount() == static_cast<std::streamsize>(sizeof(out));
}

} // namespace

bool QoiEncode(uint32_t width, uint32_t height, uint8_t channels, uint8_t colorspace) {
    if (channels != 3 && channels != 4) {
        return false;
    }
    if (colorspace != 0 && colorspace != 1) {
        return false;
    }

    // qoi-header part
    QoiWriteChar('q');
    QoiWriteChar('o');
    QoiWriteChar('i');
    QoiWriteChar('f');
    QoiWriteU32(width);
    QoiWriteU32(height);
    QoiWriteU8(channels);
    QoiWriteU8(colorspace);

    // qoi-data part
    uint8_t history[64][4];
    std::memset(history, 0, sizeof(history));

    uint8_t prev_r = 0u;
    uint8_t prev_g = 0u;
    uint8_t prev_b = 0u;
    uint8_t prev_a = 255u;

    int run = 0;
    const std::size_t px_num = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);

    for (std::size_t i = 0; i < px_num; ++i) {
        uint8_t r = QoiReadU8();
        uint8_t g = QoiReadU8();
        uint8_t b = QoiReadU8();
        uint8_t a = (channels == 4) ? QoiReadU8() : 255u;

        if (r == prev_r && g == prev_g && b == prev_b && a == prev_a) {
            ++run;
            if (run == 62 || i + 1 == px_num) {
                QoiWriteU8(QOI_OP_RUN_TAG | static_cast<uint8_t>(run - 1));
                run = 0;
            }
        } else {
            if (run > 0) {
                QoiWriteU8(QOI_OP_RUN_TAG | static_cast<uint8_t>(run - 1));
                run = 0;
            }

            const int index_pos = QoiColorHash(r, g, b, a);
            if (history[index_pos][0] == r && history[index_pos][1] == g &&
                history[index_pos][2] == b && history[index_pos][3] == a) {
                QoiWriteU8(QOI_OP_INDEX_TAG | static_cast<uint8_t>(index_pos));
            } else {
                history[index_pos][0] = r;
                history[index_pos][1] = g;
                history[index_pos][2] = b;
                history[index_pos][3] = a;

                if (a == prev_a) {
                    // Differences are computed modulo 256 and interpreted as signed 8-bit
                    // values, matching the canonical QOI reference implementation.
                    const int vr = static_cast<int>(static_cast<int8_t>(r - prev_r));
                    const int vg = static_cast<int>(static_cast<int8_t>(g - prev_g));
                    const int vb = static_cast<int>(static_cast<int8_t>(b - prev_b));

                    if (vr >= -2 && vr <= 1 && vg >= -2 && vg <= 1 && vb >= -2 && vb <= 1) {
                        QoiWriteU8(QOI_OP_DIFF_TAG |
                                   static_cast<uint8_t>((vr + 2) << 4) |
                                   static_cast<uint8_t>((vg + 2) << 2) |
                                   static_cast<uint8_t>(vb + 2));
                    } else {
                        const int vg_r = vr - vg;
                        const int vg_b = vb - vg;
                        if (vg >= -32 && vg <= 31 && vg_r >= -8 && vg_r <= 7 &&
                            vg_b >= -8 && vg_b <= 7) {
                            QoiWriteU8(QOI_OP_LUMA_TAG | static_cast<uint8_t>(vg + 32));
                            QoiWriteU8(static_cast<uint8_t>((vg_r + 8) << 4) |
                                       static_cast<uint8_t>(vg_b + 8));
                        } else {
                            QoiWriteU8(QOI_OP_RGB_TAG);
                            QoiWriteU8(r);
                            QoiWriteU8(g);
                            QoiWriteU8(b);
                        }
                    }
                } else {
                    QoiWriteU8(QOI_OP_RGBA_TAG);
                    QoiWriteU8(r);
                    QoiWriteU8(g);
                    QoiWriteU8(b);
                    QoiWriteU8(a);
                }
            }
        }

        prev_r = r;
        prev_g = g;
        prev_b = b;
        prev_a = a;
    }

    // qoi-padding part
    for (std::size_t i = 0; i < sizeof(QOI_PADDING) / sizeof(QOI_PADDING[0]); ++i) {
        QoiWriteU8(QOI_PADDING[i]);
    }

    return true;
}

bool QoiDecode(uint32_t &width, uint32_t &height, uint8_t &channels, uint8_t &colorspace) {
    char c1 = QoiReadChar();
    char c2 = QoiReadChar();
    char c3 = QoiReadChar();
    char c4 = QoiReadChar();
    if (c1 != 'q' || c2 != 'o' || c3 != 'i' || c4 != 'f') {
        return false;
    }

    width = QoiReadU32();
    height = QoiReadU32();
    channels = QoiReadU8();
    colorspace = QoiReadU8();

    if (channels != 3 && channels != 4) {
        return false;
    }
    if (colorspace != 0 && colorspace != 1) {
        return false;
    }

    uint8_t history[64][4];
    std::memset(history, 0, sizeof(history));

    uint8_t prev_r = 0u;
    uint8_t prev_g = 0u;
    uint8_t prev_b = 0u;
    uint8_t prev_a = 255u;

    int run = 0;
    const std::size_t px_num = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);

    for (std::size_t i = 0; i < px_num; ++i) {
        uint8_t r, g, b, a;

        if (run > 0) {
            --run;
            r = prev_r;
            g = prev_g;
            b = prev_b;
            a = prev_a;
        } else {
            uint8_t tag;
            if (!QoiReadByte(tag)) {
                return false;
            }

            if (tag == QOI_OP_RGB_TAG) {
                if (!QoiReadByte(r) || !QoiReadByte(g) || !QoiReadByte(b)) {
                    return false;
                }
                a = prev_a;
            } else if (tag == QOI_OP_RGBA_TAG) {
                if (!QoiReadByte(r) || !QoiReadByte(g) || !QoiReadByte(b) || !QoiReadByte(a)) {
                    return false;
                }
            } else if ((tag & QOI_MASK_2) == QOI_OP_INDEX_TAG) {
                const int index_pos = tag & 0x3f;
                r = history[index_pos][0];
                g = history[index_pos][1];
                b = history[index_pos][2];
                a = history[index_pos][3];
            } else if ((tag & QOI_MASK_2) == QOI_OP_DIFF_TAG) {
                const int vr = ((tag >> 4) & 0x03) - 2;
                const int vg = ((tag >> 2) & 0x03) - 2;
                const int vb = (tag & 0x03) - 2;
                r = static_cast<uint8_t>(static_cast<int>(prev_r) + vr);
                g = static_cast<uint8_t>(static_cast<int>(prev_g) + vg);
                b = static_cast<uint8_t>(static_cast<int>(prev_b) + vb);
                a = prev_a;
            } else if ((tag & QOI_MASK_2) == QOI_OP_LUMA_TAG) {
                uint8_t b2;
                if (!QoiReadByte(b2)) {
                    return false;
                }
                const int vg = (tag & 0x3f) - 32;
                const int vg_r = ((b2 >> 4) & 0x0f) - 8;
                const int vg_b = (b2 & 0x0f) - 8;
                r = static_cast<uint8_t>(static_cast<int>(prev_r) + vg + vg_r);
                g = static_cast<uint8_t>(static_cast<int>(prev_g) + vg);
                b = static_cast<uint8_t>(static_cast<int>(prev_b) + vg + vg_b);
                a = prev_a;
            } else if ((tag & QOI_MASK_2) == QOI_OP_RUN_TAG) {
                run = tag & 0x3f;
                r = prev_r;
                g = prev_g;
                b = prev_b;
                a = prev_a;
            } else {
                return false;
            }
        }

        const int index_pos = QoiColorHash(r, g, b, a);
        history[index_pos][0] = r;
        history[index_pos][1] = g;
        history[index_pos][2] = b;
        history[index_pos][3] = a;

        prev_r = r;
        prev_g = g;
        prev_b = b;
        prev_a = a;

        QoiWriteU8(r);
        QoiWriteU8(g);
        QoiWriteU8(b);
        if (channels == 4) {
            QoiWriteU8(a);
        }
    }

    bool valid = true;
    for (std::size_t i = 0; i < sizeof(QOI_PADDING) / sizeof(QOI_PADDING[0]); ++i) {
        uint8_t byte;
        if (!QoiReadByte(byte) || byte != QOI_PADDING[i]) {
            valid = false;
        }
    }

    return valid;
}

#endif // QOI_FORMAT_CODEC_QOI_H_
