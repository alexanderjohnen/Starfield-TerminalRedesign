#include "pch.h"
#include "livebg.h"

#include <d3d11.h>
#include <dxgi1_2.h>

namespace livebg
{
    namespace
    {
        template <class T>
        struct Com
        {
            T* p = nullptr;
            ~Com()
            {
                if (p) {
                    p->Release();
                }
            }
            T** operator&() { return &p; }
            T*  operator->() const { return p; }
        };

        // DDS header for uncompressed 32-bit BGRA (A8R8G8B8)
        // returns an error text, empty = written
        std::string WriteDds(const std::filesystem::path& out, std::uint32_t w, std::uint32_t h, const std::vector<std::uint8_t>& px)
        {
            // a manual install may have no Data\textures\interface yet (Nexus user, 13.12.): the write failed silently
            std::error_code ec;
            std::filesystem::create_directories(out.parent_path(), ec);
            std::uint32_t hdr[32]{};
            hdr[0] = 0x20534444;              // "DDS "
            hdr[1] = 124;                     // header size
            hdr[2] = 0x1 | 0x2 | 0x4 | 0x1000 | 0x8;  // caps|height|width|pixelformat|pitch
            hdr[3] = h;
            hdr[4] = w;
            hdr[5] = w * 4;                   // pitch
            hdr[19] = 32;                     // pixel format size
            hdr[20] = 0x41;                   // RGB | ALPHAPIXELS
            hdr[22] = 32;                     // bit count
            hdr[23] = 0x00FF0000;             // R
            hdr[24] = 0x0000FF00;             // G
            hdr[25] = 0x000000FF;             // B
            hdr[26] = 0xFF000000;             // A
            hdr[27] = 0x1000;                 // caps: texture
            std::ofstream f(out, std::ios::binary | std::ios::trunc);
            f.write(reinterpret_cast<const char*>(hdr), sizeof(hdr));
            f.write(reinterpret_cast<const char*>(px.data()), static_cast<std::streamsize>(px.size()));
            f.close();
            if (!f) {
                return "cannot write " + out.string() + (ec ? " (folder: " + ec.message() + ")" : "");
            }
            return {};
        }
    }

    std::string CaptureToDds(HWND game, const std::filesystem::path& out, std::uint32_t factor)
    {
        Com<ID3D11Device>        dev;
        Com<ID3D11DeviceContext> ctx;
        D3D_FEATURE_LEVEL        fl{};
        if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &dev, &fl, &ctx))) {
            return "D3D11CreateDevice";
        }
        Com<IDXGIDevice>  dxgiDev;
        Com<IDXGIAdapter> adapter;
        if (FAILED(dev->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void**>(&dxgiDev))) || FAILED(dxgiDev->GetAdapter(&adapter))) {
            return "adapter";
        }
        // the output whose monitor holds the game window
        const HMONITOR mon = MonitorFromWindow(game, MONITOR_DEFAULTTOPRIMARY);
        Com<IDXGIOutput1> out1;
        RECT              desk{};
        for (UINT i = 0;; ++i) {
            Com<IDXGIOutput> o;
            if (adapter->EnumOutputs(i, &o) == DXGI_ERROR_NOT_FOUND) {
                break;
            }
            DXGI_OUTPUT_DESC d{};
            o->GetDesc(&d);
            if (d.Monitor == mon) {
                desk = d.DesktopCoordinates;
                o->QueryInterface(__uuidof(IDXGIOutput1), reinterpret_cast<void**>(&out1));
                break;
            }
        }
        if (!out1.p) {
            return "no output for the game monitor";
        }
        Com<IDXGIOutputDuplication> dup;
        // only one duplication per output at a time: another capture (the
        // inventory's own live background) can hold it for a moment
        HRESULT dupHr = E_FAIL;
        for (int attempt = 0; attempt < 6; ++attempt) {
            dupHr = out1->DuplicateOutput(dev.p, &dup);
            if (SUCCEEDED(dupHr)) {
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
        }
        if (FAILED(dupHr)) {
            return std::format("DuplicateOutput {:#x}", static_cast<std::uint32_t>(dupHr));
        }
        // the first frame can be empty; take the next real one
        Com<IDXGIResource>      res;
        DXGI_OUTDUPL_FRAME_INFO info{};
        HRESULT                 hr = S_OK;
        for (int tries = 0; tries < 4; ++tries) {
            hr = dup->AcquireNextFrame(100, &info, &res);
            if (SUCCEEDED(hr) && info.LastPresentTime.QuadPart != 0) {
                break;
            }
            if (SUCCEEDED(hr)) {
                if (res.p) {
                    res.p->Release();
                    res.p = nullptr;
                }
                dup->ReleaseFrame();
            }
        }
        if (FAILED(hr) || !res.p) {
            return std::format("AcquireNextFrame {:#x}", static_cast<std::uint32_t>(hr));
        }
        Com<ID3D11Texture2D> tex;
        res->QueryInterface(__uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&tex));
        D3D11_TEXTURE2D_DESC td{};
        tex->GetDesc(&td);
        if (td.Format != DXGI_FORMAT_B8G8R8A8_UNORM) {
            dup->ReleaseFrame();
            return std::format("format {} (HDR?)", static_cast<int>(td.Format));
        }
        td.Usage = D3D11_USAGE_STAGING;
        td.BindFlags = 0;
        td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        td.MiscFlags = 0;
        Com<ID3D11Texture2D> staging;
        if (FAILED(dev->CreateTexture2D(&td, nullptr, &staging))) {
            dup->ReleaseFrame();
            return "staging";
        }
        ctx->CopyResource(staging.p, tex.p);
        dup->ReleaseFrame();
        D3D11_MAPPED_SUBRESOURCE map{};
        if (FAILED(ctx->Map(staging.p, 0, D3D11_MAP_READ, 0, &map))) {
            return "map";
        }
        // only the game window's client area (the monitor can be wider -
        // a 5120 wide screen with the game windowed in the middle)
        RECT  cr{};
        POINT o{ 0, 0 };
        GetClientRect(game, &cr);
        ClientToScreen(game, &o);
        const auto cx = std::clamp<LONG>(o.x - desk.left, 0, static_cast<LONG>(td.Width) - 2);
        const auto cy = std::clamp<LONG>(o.y - desk.top, 0, static_cast<LONG>(td.Height) - 2);
        const auto cw = std::min<LONG>(cr.right - cr.left, static_cast<LONG>(td.Width) - cx);
        const auto ch = std::min<LONG>(cr.bottom - cr.top, static_cast<LONG>(td.Height) - cy);
        // 1/f size (box filter), alpha opaque - the SWF blurs it anyway, and
        // a small file loads faster (the inventory shows petrol until then)
        const std::uint32_t f = std::clamp<std::uint32_t>(factor, 1, 8);
        const std::uint32_t w = static_cast<std::uint32_t>(cw) / f, h = static_cast<std::uint32_t>(ch) / f;
        std::vector<std::uint8_t> px(static_cast<std::size_t>(w) * h * 4);
        const auto* src = static_cast<const std::uint8_t*>(map.pData) + static_cast<std::size_t>(cy) * map.RowPitch + static_cast<std::size_t>(cx) * 4;
        for (std::uint32_t y = 0; y < h; ++y) {
            auto* d = px.data() + static_cast<std::size_t>(y) * w * 4;
            for (std::uint32_t x = 0; x < w; ++x) {
                std::uint32_t sum[3]{};
                for (std::uint32_t yy = 0; yy < f; ++yy) {
                    const auto* r = src + static_cast<std::size_t>(y * f + yy) * map.RowPitch + static_cast<std::size_t>(x * f) * 4;
                    for (std::uint32_t xx = 0; xx < f; ++xx) {
                        for (int c = 0; c < 3; ++c) {
                            sum[c] += r[xx * 4 + c];
                        }
                    }
                }
                for (int c = 0; c < 3; ++c) {
                    d[x * 4 + c] = static_cast<std::uint8_t>(sum[c] / (f * f));
                }
                d[x * 4 + 3] = 255;
            }
        }
        ctx->Unmap(staging.p, 0);
        // a black picture (the data menu has already stopped the world) is no
        // picture: the caller keeps the last good one
        {
            std::uint64_t total = 0;
            for (std::size_t i = 0; i + 3 < px.size(); i += 4) {
                total += px[i] + px[i + 1] + px[i + 2];
            }
            if (total / (static_cast<std::uint64_t>(w) * h * 3 + 1) < 6) {
                return "black picture";
            }
        }
        // shown blurred and darkened behind the terminal frame like the pause menu (measured
        // 18.10.: sky 214 in the game -> 159/161/163 behind the ESC menu): three 3x3 box
        // passes, then R*0.745, G*0.752, B*0.762
        if (w > 2 && h > 2) {
            std::vector<std::uint8_t> tmp(px.size());
            const auto                W = static_cast<std::int64_t>(w), H = static_cast<std::int64_t>(h);
            for (int pass = 0; pass < 3; ++pass) {
                for (std::int64_t y = 0; y < H; ++y) {
                    for (std::int64_t x = 0; x < W; ++x) {
                        for (int c = 0; c < 3; ++c) {
                            int sum = 0;
                            for (std::int64_t dx = -1; dx <= 1; ++dx) {
                                sum += px[static_cast<std::size_t>((y * W + std::clamp<std::int64_t>(x + dx, 0, W - 1)) * 4 + c)];
                            }
                            tmp[static_cast<std::size_t>((y * W + x) * 4 + c)] = static_cast<std::uint8_t>(sum / 3);
                        }
                        tmp[static_cast<std::size_t>((y * W + x) * 4 + 3)] = 255;
                    }
                }
                for (std::int64_t y = 0; y < H; ++y) {
                    for (std::int64_t x = 0; x < W; ++x) {
                        for (int c = 0; c < 3; ++c) {
                            int sum = 0;
                            for (std::int64_t dy = -1; dy <= 1; ++dy) {
                                sum += tmp[static_cast<std::size_t>((std::clamp<std::int64_t>(y + dy, 0, H - 1) * W + x) * 4 + c)];
                            }
                            px[static_cast<std::size_t>((y * W + x) * 4 + c)] = static_cast<std::uint8_t>(sum / 3);
                        }
                    }
                }
            }
            for (std::size_t i = 0; i + 3 < px.size(); i += 4) {
                px[i + 0] = static_cast<std::uint8_t>(px[i + 0] * 762 / 1000);  // B
                px[i + 1] = static_cast<std::uint8_t>(px[i + 1] * 752 / 1000);  // G
                px[i + 2] = static_cast<std::uint8_t>(px[i + 2] * 745 / 1000);  // R
            }
        }
        return WriteDds(out, w, h, px);
    }
}
