#include "uwp_config_ui.h"
#include "d3d11_bridge.h"
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>

namespace uwp_recomp {
namespace config_ui {

static UwpConfig g_cfg{};
static std::string g_cfgPath = "recomp\\saves\\uwp_config.ini";
static bool g_open = false;
static int g_sel = 0;
static DisplayApplyFn g_applyFn = nullptr;
static bool g_nativeMenuOpen = false;
static int g_nativeExitCooldown = 0;
static int g_pendingSfx = 0;

// Previous frame edge-trigger states
static bool g_prevToggle = false;
static bool g_prevUp = false;
static bool g_prevDown = false;
static bool g_prevLeft = false;
static bool g_prevRight = false;
static bool g_prevAccept = false;
static bool g_prevBack = false;

struct ResOpt {
  uint32_t w, h;
  const char *label;
};
static constexpr ResOpt kResOpts[] = {
    {1280, 720, "1280 x 720 (16:9 720p)"},
    {1720, 720, "1720 x 720 (21:9 720p)"},
    {1920, 1080, "1920 x 1080 (16:9 1080p)"},
    {2560, 1080, "2560 x 1080 (21:9 1080p)"},
    {2560, 1440, "2560 x 1440 (16:9 1440p)"},
    {3440, 1440, "3440 x 1440 (21:9 UWQHD)"},
    {3840, 1600, "3840 x 1600 (21:9 QHD+)"},
    {3840, 2160, "3840 x 2160 (16:9 4K)"},
    {5120, 2160, "5120 x 2160 (21:9 5K2K)"},
};
static constexpr int kNumResOpts = 9;
static constexpr int kNumMenuItems = 20;

static int FindResIndex(uint32_t w, uint32_t h) {
  for (int i = 0; i < kNumResOpts; ++i) {
    if (kResOpts[i].w == w && kResOpts[i].h == h)
      return i;
  }
  return 1; // Default 1080p
}

static void SyncBridgeSettings() {
    d3d11_bridge::SetWidescreenHorPlus(g_cfg.widescreenHorPlus);
    d3d11_bridge::SetEnhancedLighting(g_cfg.enhancedLighting);
    static const float kAmbVals[3] = { 0.25f, 0.48f, 0.65f };
    int idx = (g_cfg.ambientLevel < 0) ? 0 : (g_cfg.ambientLevel > 2 ? 2 : g_cfg.ambientLevel);
    d3d11_bridge::SetCharAmbient(kAmbVals[idx]);
    d3d11_bridge::SetSsaoEnabled(g_cfg.ssao);
    d3d11_bridge::SetHdrBloomEnabled(g_cfg.hdrBloom);
    d3d11_bridge::SetCharRimSpecEnabled(g_cfg.charRimSpec);
    d3d11_bridge::SetCharMeshDetailEnabled(g_cfg.charMeshDetail);
    d3d11_bridge::SetWorldDetailEnabled(g_cfg.worldDetail);
    d3d11_bridge::SetGodRaysEnabled(g_cfg.godRays);
    d3d11_bridge::SetAaCasEnabled(g_cfg.aaCas);
    d3d11_bridge::SetContactShadowsEnabled(g_cfg.contactShadows);
    d3d11_bridge::SetSsrEnabled(g_cfg.ssr);
    d3d11_bridge::SetSsgiEnabled(g_cfg.ssgi);
    d3d11_bridge::SetMissionFogEnabled(g_cfg.missionFog);
    d3d11_bridge::SetRainFxEnabled(g_cfg.rainFx);
    d3d11_bridge::SetHorrorModeEnabled(g_cfg.horrorMode);
    d3d11_bridge::SetVsyncEnabled(g_cfg.vsync);
}

void Load(const char *configPath) {
  if (configPath && *configPath)
    g_cfgPath = configPath;
  // Inherit resolution defaults from recomp\recomp_config.ini first if
  // uwp_config.ini doesn't exist yet
  if (FILE *rf = std::fopen("recomp\\recomp_config.ini", "r")) {
    char line[256]{};
    while (std::fgets(line, sizeof(line), rf)) {
      uint32_t v = 0;
      if (std::sscanf(line, "Width=%u", &v) == 1 && v >= 640 && v <= 7680)
        g_cfg.width = v;
      else if (std::sscanf(line, "Height=%u", &v) == 1 && v >= 480 && v <= 4320)
        g_cfg.height = v;
      else if (std::sscanf(line, "Fullscreen=%u", &v) == 1)
        g_cfg.fullscreen = (v != 0);
      else if (std::sscanf(line, "Widescreen=%u", &v) == 1)
        g_cfg.widescreenHorPlus = (v != 0);
    }
    std::fclose(rf);
  }
  if (FILE* f = std::fopen(g_cfgPath.c_str(), "r")) {
        char line[256]{};
        while (std::fgets(line, sizeof(line), f)) {
            uint32_t v = 0;
            if (std::sscanf(line, "Width=%u", &v) == 1 && v >= 640 && v <= 7680) g_cfg.width = v;
            else if (std::sscanf(line, "Height=%u", &v) == 1 && v >= 480 && v <= 4320) g_cfg.height = v;
            else if (std::sscanf(line, "Fullscreen=%u", &v) == 1) g_cfg.fullscreen = (v != 0);
            else if (std::sscanf(line, "Widescreen=%u", &v) == 1) g_cfg.widescreenHorPlus = (v != 0);
            else if (std::sscanf(line, "EnhancedLighting=%u", &v) == 1) g_cfg.enhancedLighting = (v != 0);
            else if (std::sscanf(line, "AmbientLevel=%u", &v) == 1 && v <= 2) g_cfg.ambientLevel = static_cast<int>(v);
            else if (std::sscanf(line, "SSAO=%u", &v) == 1) g_cfg.ssao = (v != 0);
            else if (std::sscanf(line, "HDRBloom=%u", &v) == 1) g_cfg.hdrBloom = (v != 0);
            else if (std::sscanf(line, "CharRimSpec=%u", &v) == 1) g_cfg.charRimSpec = (v != 0);
            else if (std::sscanf(line, "CharMeshDetail=%u", &v) == 1) g_cfg.charMeshDetail = (v != 0);
            else if (std::sscanf(line, "WorldDetail=%u", &v) == 1) g_cfg.worldDetail = (v != 0);
            else if (std::sscanf(line, "GodRays=%u", &v) == 1) g_cfg.godRays = (v != 0);
            else if (std::sscanf(line, "AntiAliasCas=%u", &v) == 1) g_cfg.aaCas = (v != 0);
            else if (std::sscanf(line, "ContactShadows=%u", &v) == 1) g_cfg.contactShadows = (v != 0);
            else if (std::sscanf(line, "SSR=%u", &v) == 1) g_cfg.ssr = (v != 0);
            else if (std::sscanf(line, "SSGI=%u", &v) == 1) g_cfg.ssgi = (v != 0);
            else if (std::sscanf(line, "MissionFog=%u", &v) == 1) g_cfg.missionFog = (v != 0);
            else if (std::sscanf(line, "RainFX=%u", &v) == 1) g_cfg.rainFx = (v != 0);
            else if (std::sscanf(line, "HorrorMode=%u", &v) == 1) g_cfg.horrorMode = (v != 0);
            else if (std::sscanf(line, "VSync=%u", &v) == 1) g_cfg.vsync = (v != 0);
            else if (std::sscanf(line, "ShowFPS=%u", &v) == 1) g_cfg.showFps = (v != 0);
        }
        std::fclose(f);
    }
    SyncBridgeSettings();
}

void Save() {
    std::error_code ec;
    auto parent = std::filesystem::path(g_cfgPath).parent_path();
    if (!parent.empty()) std::filesystem::create_directories(parent, ec);
    if (FILE* f = std::fopen(g_cfgPath.c_str(), "w")) {
        std::fprintf(f,
            "Width=%u\nHeight=%u\nFullscreen=%u\nWidescreen=%u\n"
            "EnhancedLighting=%u\nAmbientLevel=%d\nSSAO=%u\nHDRBloom=%u\nCharRimSpec=%u\nCharMeshDetail=%u\nWorldDetail=%u\nGodRays=%u\nAntiAliasCas=%u\nContactShadows=%u\nSSR=%u\nSSGI=%u\n"
            "MissionFog=%u\nRainFX=%u\nHorrorMode=%u\nVSync=%u\nShowFPS=%u\n",
            g_cfg.width, g_cfg.height, g_cfg.fullscreen ? 1u : 0u,
            g_cfg.widescreenHorPlus ? 1u : 0u, g_cfg.enhancedLighting ? 1u : 0u,
            g_cfg.ambientLevel, g_cfg.ssao ? 1u : 0u, g_cfg.hdrBloom ? 1u : 0u,
            g_cfg.charRimSpec ? 1u : 0u, g_cfg.charMeshDetail ? 1u : 0u,
            g_cfg.worldDetail ? 1u : 0u, g_cfg.godRays ? 1u : 0u,
            g_cfg.aaCas ? 1u : 0u, g_cfg.contactShadows ? 1u : 0u,
            g_cfg.ssr ? 1u : 0u, g_cfg.ssgi ? 1u : 0u,
            g_cfg.missionFog ? 1u : 0u, g_cfg.rainFx ? 1u : 0u,
            g_cfg.horrorMode ? 1u : 0u,
            g_cfg.vsync ? 1u : 0u, g_cfg.showFps ? 1u : 0u);
        std::fclose(f);
    }
}

const UwpConfig &Get() { return g_cfg; }
UwpConfig &GetMutable() { return g_cfg; }
bool IsOpen() { return g_open; }
void SetOpen(bool open) { g_open = open; }
void Toggle() {
  g_open = !g_open;
  if (!g_open)
    Save();
}
void SetDisplayApplyCallback(DisplayApplyFn fn) { g_applyFn = fn; }

void EnterNativeGraphicsMenu() {
  g_nativeMenuOpen = true;
  g_open = false;
  g_sel = 0;
  g_prevUp = g_prevDown = g_prevLeft = g_prevRight = g_prevAccept = g_prevBack =
      true;
}
void ExitNativeGraphicsMenu() {
  if (g_nativeMenuOpen) {
    Save();
    g_nativeMenuOpen = false;
  }
}
bool IsNativeGraphicsMenuOpen() { return g_nativeMenuOpen; }
int GetItemCount() { return kNumMenuItems; }
int GetSelectedIndex() { return g_sel; }
int ConsumeNativeSfxEvent() {
  int e = g_pendingSfx;
  g_pendingSfx = 0;
  return e;
}
bool ToggleHorrorMode() {
  g_cfg.horrorMode = !g_cfg.horrorMode;
  SyncBridgeSettings();
  Save();
  return g_cfg.horrorMode;
}
bool IsHorrorModeEnabled() { return g_cfg.horrorMode; }

void GetItemText(int idx, char* outLabel, int labelCap, char* outValue, int valueCap) {
    const char* ambNames[3] = { "Low", "Balanced", "Bright" };
    int ambIdx = (g_cfg.ambientLevel < 0) ? 0 : (g_cfg.ambientLevel > 2 ? 2 : g_cfg.ambientLevel);
    uint32_t liveW = d3d11_bridge::GetWidth();
    uint32_t liveH = d3d11_bridge::GetHeight();
    char resBuf[48]{};
    if (g_cfg.fullscreen) {
        std::snprintf(resBuf, sizeof(resBuf), "Native %ux%u", liveW, liveH);
    } else {
        std::snprintf(resBuf, sizeof(resBuf), "%ux%u", liveW, liveH);
    }
    static const char* kLabels[kNumMenuItems] = {
        "Screen Size",
        "Display Mode",
        "Widescreen",
        "Dynamic Lights",
        "Char Ambient",
        "SSAO",
        "Hdr Bloom",
        "Char Specular",
        "Char Mesh HD",
        "World Detail",
        "God Rays",
        "AA & Sharpen",
        "Contact Shadow",
        "SSR Gloss",
        "SSGI Bounce",
        "Mission 1 Fog",
        "Storm Fx",
        "VSync",
        "Show FPS",
        "Back",
    };
    const char* vals[kNumMenuItems] = {
        resBuf,
        g_cfg.fullscreen        ? "Fullscreen" : "Windowed",
        g_cfg.widescreenHorPlus ? "Hor+"       : "4:3",
        g_cfg.enhancedLighting  ? "On"         : "Off",
        ambNames[ambIdx],
        g_cfg.ssao              ? "On"         : "Off",
        g_cfg.hdrBloom          ? "On"         : "Off",
        g_cfg.charRimSpec       ? "On"         : "Off",
        g_cfg.charMeshDetail    ? "On"         : "Off",
        g_cfg.worldDetail       ? "On"         : "Off",
        g_cfg.godRays           ? "On"         : "Off",
        g_cfg.aaCas             ? "On"         : "Off",
        g_cfg.contactShadows    ? "On"         : "Off",
        g_cfg.ssr               ? "On"         : "Off",
        g_cfg.ssgi              ? "On"         : "Off",
        g_cfg.missionFog        ? "On"         : "Off",
        g_cfg.rainFx            ? "On"         : "Off",
        g_cfg.vsync             ? "On"         : "Off",
        g_cfg.showFps           ? "On"         : "Off",
        "",
    };
    if (idx < 0 || idx >= kNumMenuItems) {
        if (outLabel && labelCap > 0) outLabel[0] = '\0';
        if (outValue && valueCap > 0) outValue[0] = '\0';
        return;
    }
    if (outLabel && labelCap > 0) std::snprintf(outLabel, labelCap, "%s", kLabels[idx]);
    if (outValue && valueCap > 0) std::snprintf(outValue, valueCap, "%s", vals[idx]);
}

static void ApplyItemDelta(int item, int dir) {
    switch (item) {
        case 0: { // Resolution
            int idx = (FindResIndex(g_cfg.width, g_cfg.height) + dir + kNumResOpts) % kNumResOpts;
            g_cfg.width  = kResOpts[idx].w;
            g_cfg.height = kResOpts[idx].h;
            if (g_applyFn) g_applyFn(g_cfg.width, g_cfg.height, g_cfg.fullscreen);
            else d3d11_bridge::Resize(g_cfg.width, g_cfg.height);
            break;
        }
        case 1: // Display Mode
            g_cfg.fullscreen = !g_cfg.fullscreen;
            if (g_applyFn) g_applyFn(g_cfg.width, g_cfg.height, g_cfg.fullscreen);
            break;
        case 2: // Widescreen Hor+
            g_cfg.widescreenHorPlus = !g_cfg.widescreenHorPlus;
            break;
        case 3: // Enhanced Dynamic Lighting (3D Volume Lights)
            g_cfg.enhancedLighting = !g_cfg.enhancedLighting;
            break;
        case 4: // Character Ambient
            g_cfg.ambientLevel = (g_cfg.ambientLevel + dir + 3) % 3;
            break;
        case 5: // SSAO
            g_cfg.ssao = !g_cfg.ssao;
            break;
        case 6: // HDR Bloom
            g_cfg.hdrBloom = !g_cfg.hdrBloom;
            break;
        case 7: // Character Rim & Specular
            g_cfg.charRimSpec = !g_cfg.charRimSpec;
            break;
        case 8: // Character Mesh HD (PN-Triangles Tessellation + Micro-Bump + SSS)
            g_cfg.charMeshDetail = !g_cfg.charMeshDetail;
            break;
        case 9: // World Detail (Procedural PBR Micro-Normals + Curved Prop Tessellation)
            g_cfg.worldDetail = !g_cfg.worldDetail;
            break;
        case 10: // Volumetric Light Shafts (God Rays)
            g_cfg.godRays = !g_cfg.godRays;
            break;
        case 11: // FXAA + AMD CAS Sharpening
            g_cfg.aaCas = !g_cfg.aaCas;
            break;
        case 12: // Screen-Space Contact Shadows
            g_cfg.contactShadows = !g_cfg.contactShadows;
            break;
        case 13: // Screen-Space Reflections (SSR)
            g_cfg.ssr = !g_cfg.ssr;
            break;
        case 14: // Screen-Space Global Illumination (SSGI)
            g_cfg.ssgi = !g_cfg.ssgi;
            break;
        case 15: // Mission 1 Layered Fog
            g_cfg.missionFog = !g_cfg.missionFog;
            break;
        case 16: // Storm Rain (Outdoor FX)
            g_cfg.rainFx = !g_cfg.rainFx;
            break;
        case 17: // VSync
            g_cfg.vsync = !g_cfg.vsync;
            break;
        case 18: // Show FPS
            g_cfg.showFps = !g_cfg.showFps;
            break;
        case 19: // Save & Close / Back
            Save();
            g_open = false;
            if (g_nativeMenuOpen) g_nativeExitCooldown = 12;
            g_nativeMenuOpen = false;
            g_pendingSfx = 3;
            break;
    }
    SyncBridgeSettings();
    Save();
}

bool UpdateInput(uint16_t xb, int16_t ly, bool keyF1, bool keyUp, bool keyDown,
                 bool keyLeft, bool keyRight, bool keyEnter, bool keyBack) {
  // Xbox controller chord: Back+Start (0x0030) OR LB+RB+Back (0x0320)
  bool padToggle = ((xb & 0x0030u) == 0x0030u) || ((xb & 0x0320u) == 0x0320u);
  bool toggleNow = padToggle || keyF1;
  if (toggleNow && !g_prevToggle) {
    if (g_nativeMenuOpen) {
      ExitNativeGraphicsMenu();
      g_pendingSfx = 3;
    } else {
      Toggle();
    }
  }
  g_prevToggle = toggleNow;

  bool activeMenu = g_open || g_nativeMenuOpen;
  if (!activeMenu) {
    g_prevUp = g_prevDown = g_prevLeft = g_prevRight = g_prevAccept =
        g_prevBack = true;
    if (g_nativeExitCooldown > 0) {
      --g_nativeExitCooldown;
      return true; // swallow trailing B/A frames so Options doesn't exit to
                   // Main Menu
    }
    return false;
  }

  bool upNow = ((xb & 0x0001u) != 0) || (ly > 18000) || keyUp;
  bool downNow = ((xb & 0x0002u) != 0) || (ly < -18000) || keyDown;
  bool leftNow = ((xb & 0x0004u) != 0) || keyLeft;
  bool rightNow = ((xb & 0x0008u) != 0) || keyRight;
  bool acceptNow = ((xb & 0x1000u) != 0) || keyEnter; // XInput A
  bool backNow = ((xb & 0x2000u) != 0) || keyBack;    // XInput B

  if (upNow && !g_prevUp) {
    g_sel = (g_sel + kNumMenuItems - 1) % kNumMenuItems;
    g_pendingSfx = 1;
  }
  if (downNow && !g_prevDown) {
    g_sel = (g_sel + 1) % kNumMenuItems;
    g_pendingSfx = 1;
  }
  if (leftNow && !g_prevLeft) {
    ApplyItemDelta(g_sel, -1);
    if (g_pendingSfx == 0)
      g_pendingSfx = 2;
  }
  if (rightNow && !g_prevRight) {
    ApplyItemDelta(g_sel, +1);
    if (g_pendingSfx == 0)
      g_pendingSfx = 2;
  }
  if (acceptNow && !g_prevAccept) {
    ApplyItemDelta(g_sel, +1);
    if (g_pendingSfx == 0)
      g_pendingSfx = 2;
  }
  if (backNow && !g_prevBack) {
    Save();
    g_open = false;
    if (g_nativeMenuOpen)
      g_nativeExitCooldown = 12;
    g_nativeMenuOpen = false;
    g_pendingSfx = 3;
  }

  g_prevUp = upNow;
  g_prevDown = downNow;
  g_prevLeft = leftNow;
  g_prevRight = rightNow;
  g_prevAccept = acceptNow;
  g_prevBack = backNow;
  return true;
}

void RenderOverlay(float fps, uint32_t drawCalls) {
  const bool hor = g_cfg.horrorMode;
  // Optional compact FPS / resolution HUD badge in top-right corner (640x480
  // virtual coords)
  if (g_cfg.showFps && !g_open) {
    char badge[64]{};
    std::snprintf(badge, sizeof(badge), "%.0f FPS | %ux%u | %u DC", fps,
                  d3d11_bridge::GetWidth(), d3d11_bridge::GetHeight(),
                  drawCalls);
    float bw = static_cast<float>(std::strlen(badge)) * 5.2f + 12.0f;
    float bx = 632.0f - bw;
    d3d11_bridge::DrawOverlayRect(bx, 8.0f, bw, 16.0f, hor ? 0xCC0A0A0Cu : 0xB812081Cu);
    d3d11_bridge::DrawOverlayRect(bx, 8.0f, bw, 1.5f, hor ? 0xFF66666Cu : 0xFF9C27B0u);
    d3d11_bridge::DrawOverlayText(bx + 6.0f, 12.5f, 0.85f, hor ? 0xFFD8D8DCu : 0xFFF3E5F5u, badge);
  }

  if (!g_open)
    return;

  // Dim backdrop
  d3d11_bridge::DrawOverlayRect(0.0f, 0.0f, 640.0f, 480.0f, hor ? 0xA0030305u : 0x8806030Au);

  // Main gothic config panel (centered in 640x480 virtual canvas)
  const float px = 110.0f, py = 28.0f, pw = 420.0f, ph = 424.0f;
  d3d11_bridge::DrawOverlayRect(px - 2.0f, py - 2.0f, pw + 4.0f, ph + 4.0f,
                                hor ? 0xFF424248u : 0xFF8E24AAu); // Outer border
  d3d11_bridge::DrawOverlayRect(px, py, pw, ph,
                                hor ? 0xF00B0B0Eu : 0xEA12081Cu); // Panel bg
  d3d11_bridge::DrawOverlayRect(px, py, pw, 38.0f, hor ? 0xFF18181Cu : 0xFF3A0F4Au); // Header bar
  d3d11_bridge::DrawOverlayRect(px, py + 38.0f, pw, 2.0f,
                                hor ? 0xFF8E1B24u : 0xFFD81B60u); // Accent rule

  d3d11_bridge::DrawOverlayText(px + 16.0f, py + 10.0f, 1.35f, 0xFFFFFFFFu,
                                "BUFFY RECOMP - UWP / XBOX CONFIG");
  d3d11_bridge::DrawOverlayText(
      px + 16.0f, py + 26.0f, 0.80f, hor ? 0xFFA0A0A8u : 0xFFCE93D8u,
      "Direct3D 11 x64 Runtime  |  Xbox Dev Mode & PC");

  const char *ambNames[3] = {"LOW (0.25)", "BALANCED (0.48)", "BRIGHT (0.65)"};
  int ambIdx = (g_cfg.ambientLevel < 0)
                   ? 0
                   : (g_cfg.ambientLevel > 2 ? 2 : g_cfg.ambientLevel);
  uint32_t liveW = d3d11_bridge::GetWidth();
  uint32_t liveH = d3d11_bridge::GetHeight();
  char resBuf[48]{};
  if (g_cfg.fullscreen) {
    std::snprintf(resBuf, sizeof(resBuf), "NATIVE (%u x %u)", liveW, liveH);
  } else {
    bool matched = false;
    for (int i = 0; i < kNumResOpts; ++i) {
      if (kResOpts[i].w == liveW && kResOpts[i].h == liveH) {
        std::snprintf(resBuf, sizeof(resBuf), "%s", kResOpts[i].label);
        matched = true;
        break;
      }
    }
    if (!matched)
      std::snprintf(resBuf, sizeof(resBuf), "%u x %u (CUSTOM)", liveW, liveH);
  }

    const char* labels[kNumMenuItems] = {
        "Resolution",
        "Display Mode",
        "Widescreen (Hor+ FOV)",
        "Enhanced Dynamic Lighting",
        "Character Ambient",
        "SSAO Ambient Occlusion",
        "HDR Bloom & Tone Map",
        "Character Rim & Specular",
        "Character Mesh HD (Tess+SSS)",
        "World Detail (PBR + Props)",
        "Volumetric Light Shafts",
        "Anti-Aliasing + CAS Sharpen",
        "Contact Shadows",
        "Screen-Space Reflections (SSR)",
        "Global Illumination (SSGI)",
        "Mission 1 Layered Fog",
        "Storm Rain (Outdoor FX)",
        "VSync",
        "Show FPS Counter",
        "Save & Close Menu",
    };
    const char* values[kNumMenuItems] = {
        resBuf,
        g_cfg.fullscreen        ? "FULLSCREEN" : "WINDOWED",
        g_cfg.widescreenHorPlus ? "ON (HOR+)"  : "OFF (4:3)",
        g_cfg.enhancedLighting  ? "ON"         : "OFF",
        ambNames[ambIdx],
        g_cfg.ssao              ? "ON"         : "OFF",
        g_cfg.hdrBloom          ? "ON"         : "OFF",
        g_cfg.charRimSpec       ? "ON"         : "OFF",
        g_cfg.charMeshDetail    ? "ON"         : "OFF",
        g_cfg.worldDetail       ? "ON"         : "OFF",
        g_cfg.godRays           ? "ON"         : "OFF",
        g_cfg.aaCas             ? "ON"         : "OFF",
        g_cfg.contactShadows    ? "ON"         : "OFF",
        g_cfg.ssr               ? "ON"         : "OFF",
        g_cfg.ssgi              ? "ON"         : "OFF",
        g_cfg.missionFog        ? "ON"         : "OFF",
        g_cfg.rainFx            ? "ON"         : "OFF",
        g_cfg.vsync             ? "ON (VSYNC)" : "OFF (UNCAPPED)",
        g_cfg.showFps           ? "ON"         : "OFF",
        "[ A / ENTER ]",
    };

    float rowY = py + 41.0f;
    const float rowH = 16.0f;
    for (int i = 0; i < kNumMenuItems; ++i) {
        bool sel = (i == g_sel);
        if (sel) {
            d3d11_bridge::DrawOverlayRect(px + 10.0f, rowY - 2.0f, pw - 20.0f, rowH - 2.0f, hor ? 0xCC28282Eu : 0xCC5E1770u);
            d3d11_bridge::DrawOverlayRect(px + 10.0f, rowY - 2.0f, 4.0f, rowH - 2.0f, hor ? 0xFFB71C1Cu : 0xFFFF4081u);
        } else if ((i & 1) == 0) {
            d3d11_bridge::DrawOverlayRect(px + 10.0f, rowY - 2.0f, pw - 20.0f, rowH - 2.0f, hor ? 0x3318181Cu : 0x33241033u);
        }
        uint32_t lblCol = sel ? 0xFFFFFFFFu : (hor ? 0xFFBDBDC4u : 0xFFD1C4E9u);
        uint32_t valCol = sel ? (hor ? 0xFFE5E5EAu : 0xFFFFD54Fu) : (hor ? 0xFF888890u : 0xFFB39DDBu);
        d3d11_bridge::DrawOverlayText(px + 22.0f, rowY + 6.5f, 1.0f, lblCol, labels[i]);
        d3d11_bridge::DrawOverlayText(px + 235.0f, rowY + 6.5f, 1.0f, valCol, values[i]);
        rowY += rowH;
    }

  // Footer bar
  d3d11_bridge::DrawOverlayRect(px, py + ph - 50.0f, pw, 1.5f, 0xFF6A1B9Au);
  char perfLine[96]{};
  std::snprintf(perfLine, sizeof(perfLine),
                "LIVE: %.1f FPS  |  %ux%u  |  %u Draws", fps,
                d3d11_bridge::GetWidth(), d3d11_bridge::GetHeight(), drawCalls);
  d3d11_bridge::DrawOverlayText(px + 16.0f, py + ph - 43.0f, 0.82f, 0xFF80CBC4u,
                                perfLine);
  d3d11_bridge::DrawOverlayText(
      px + 16.0f, py + ph - 30.0f, 0.80f, 0xFFFFD54Fu,
      "GITHUB: https://github.com/FallenAzazel/BtVS_recomp");
  d3d11_bridge::DrawOverlayText(px + 16.0f, py + ph - 16.0f, 0.80f, 0xFFB39DDBu,
                                "D-Pad/Arrows: Select  |  A/Left/Right: Change "
                                " |  B / F1 / Back+Start: Close");
}

} // namespace config_ui
} // namespace uwp_recomp
