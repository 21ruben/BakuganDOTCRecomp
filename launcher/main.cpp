// Native Windows launcher. No game data or translated guest code is embedded.
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <bcrypt.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <array>
#include <stdexcept>
#include "compatibility.h"

namespace fs = std::filesystem;
namespace {
fs::path exeDir, settingsFile;
HWND folderEdit{}, modeBox{}, sizeBox{}, effectBox{}, rememberBox{}, afBox{}, asyncBox{};
HFONT font{}, fontTitle{}, fontSection{}, fontSmall{}, fontPlay{};
HICON appIcon{};
int dpi = 96;
const wchar_t* sizes[] = {L"1280 x 720 (1x)", L"1600 x 900 (2x SS)", L"1920 x 1080 (2x SS)", L"2560 x 1440 (2x)", L"3840 x 2160 (3x)"};
const int widths[] = {1280,1600,1920,2560,3840}, heights[] = {720,900,1080,1440,2160};
// Xenos internal resolution scale applied alongside the window size.
const int scales[] = {1,2,2,2,3};
const wchar_t* effects[] = {L"none", L"fxaa", L"fxaa_extreme"};
struct Settings { std::wstring folder; int mode = 0, size = 0, effect = 0; bool show = true;
  int aniso = 2;               // índice del selector de filtrado anisotrópico
  bool asyncShaders = true; } settings;

// User-facing text. The language follows the Windows UI language (Spanish or
// English) and can be forced with --lang=es / --lang=en.
struct Strings {
  const wchar_t* windowTitle;
  const wchar_t* subtitle;
  const wchar_t* folderLabel;
  const wchar_t* browse;
  const wchar_t* browseTitle;
  const wchar_t* displayLabel;
  const wchar_t* windowed;
  const wchar_t* fullscreen;
  const wchar_t* sizeLabel;
  const wchar_t* sizeNote;
  const wchar_t* effectLabel;
  const wchar_t* effectOff;
  const wchar_t* effectNote;
  const wchar_t* showAtStartup;
  const wchar_t* showAtStartupNote;
  const wchar_t* play;
  const wchar_t* errMissingXex;
  const wchar_t* errBadXex;
  const wchar_t* errBadFile;
  const wchar_t* errBadFileHint;
  const wchar_t* errIncompletePackage;
  const wchar_t* errLaunchFailed;
  const wchar_t* errLaunchFailedHint;
  const wchar_t* errReadWrite;
  const wchar_t* errInit;
  const wchar_t* errNoIso;
  const wchar_t* errNoSpace;
  const wchar_t* extracting;
  const wchar_t* sectionGame;
  const wchar_t* sectionDisplay;
  const wchar_t* sectionGfx;
  const wchar_t* afLabel;
  const wchar_t* afOptions[5];
  const wchar_t* asyncShadersLabel;
};
const Strings kSpanish{
  L"Bakugan: Defenders of the Core — Configuración",
  L"Selecciona tu copia del juego y cómo quieres abrirlo.",
  L"Juego original (carpeta extraída o ISO)",
  L"Examinar…",
  L"Selecciona default.xex o la imagen ISO de tu copia de Xbox 360",
  L"Pantalla",
  L"Ventana",
  L"Pantalla completa (escritorio)",
  L"Resolución",
  L"Escala interna Xenos: 1x (720p), 2x (1440p) o 3x (4K).",
  L"Suavizado de bordes (experimental)",
  L"Desactivado",
  L"Puede suavizar también textos y detalles. Se aplica al abrir el juego.",
  L"Mostrar esta configuración al iniciar",
  L"Puedes volver usando el acceso directo «Configurar».",
  L"Jugar",
  L"Selecciona la carpeta extraída del juego, el archivo default.xex o una imagen ISO.",
  L"Esta versión de default.xex no es compatible o el archivo está modificado. Consulta README.md para identificar la copia admitida.",
  L"Falta un archivo del juego o su tamaño no coincide: ",
  L". Revisa la extracción de tu copia.",
  L"El paquete está incompleto: falta ",
  L"Windows no pudo iniciar el juego. Código: ",
  L". Consulta los requisitos y las políticas de seguridad del equipo.",
  L"No se pudieron leer los archivos o guardar los ajustes. Comprueba los permisos y la carpeta seleccionada.",
  L"No se pudo inicializar el configurador o leer los archivos.",
  L"El archivo seleccionado no parece una imagen válida de Xbox 360 (XDVDFS).",
  L"No hay espacio libre suficiente en el disco para extraer la imagen ISO.",
  L"Extrayendo…",
  L"Juego",
  L"Pantalla",
  L"Mejoras gráficas",
  L"Filtrado anisotrópico",
  {L"Predeterminado", L"2x", L"4x", L"8x", L"16x"},
  L"Compilar shaders en segundo plano (menos tirones)",
};
const Strings kEnglish{
  L"Bakugan: Defenders of the Core — Settings",
  L"Select your copy of the game and how you want to open it.",
  L"Original game (extracted folder or ISO)",
  L"Browse…",
  L"Select default.xex or the ISO image of your Xbox 360 copy",
  L"Display",
  L"Windowed",
  L"Fullscreen (desktop resolution)",
  L"Resolution",
  L"Xenos internal scale: 1x (720p), 2x (1440p), or 3x (4K).",
  L"Anti-aliasing (experimental)",
  L"Off",
  L"May also soften text and fine details. Applied when the game starts.",
  L"Show these settings at startup",
  L"You can come back using the \x201C" L"Configure\x201D shortcut.",
  L"Play",
  L"Select the extracted game folder, its default.xex file, or an ISO image.",
  L"This version of default.xex is not supported or the file has been modified. See README.md to identify the supported copy.",
  L"A game file is missing or its size does not match: ",
  L". Check your extraction.",
  L"The package is incomplete. Missing: ",
  L"Windows could not start the game. Code: ",
  L". Check the requirements and this computer's security policies.",
  L"Could not read the files or save the settings. Check permissions and the selected folder.",
  L"Could not initialize the launcher or read its files.",
  L"The selected file does not look like a valid Xbox 360 disc image (XDVDFS).",
  L"Not enough free disk space to extract the ISO image.",
  L"Extracting…",
  L"Game",
  L"Display",
  L"Graphics enhancements",
  L"Anisotropic filtering",
  {L"Default", L"2x", L"4x", L"8x", L"16x"},
  L"Compile shaders in background (less stutter)",
};
const Strings* ui = &kEnglish;
void SelectLanguage(const std::wstring& forced) {
  if (forced == L"es") { ui = &kSpanish; return; }
  if (forced == L"en") { ui = &kEnglish; return; }
  ui = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_SPANISH ? &kSpanish : &kEnglish;
}

int Scale(int n) { return MulDiv(n, dpi, 96); }
void Error(HWND parent, const std::wstring& message) {
  MessageBoxW(parent, message.c_str(), L"Bakugan DOTC", MB_OK | MB_ICONERROR);
}
std::wstring Text(HWND control) {
  std::wstring value(GetWindowTextLengthW(control) + 1, L'\0');
  GetWindowTextW(control, value.data(), static_cast<int>(value.size()));
  value.resize(wcslen(value.c_str()));
  return value;
}
void LoadSettings() {
  std::vector<wchar_t> path(32768);
  GetPrivateProfileStringW(L"Launcher", L"GameFolder", L"", path.data(),
                          static_cast<DWORD>(path.size()), settingsFile.c_str());
  settings.folder = path.data();
  settings.mode = GetPrivateProfileIntW(L"Launcher", L"Fullscreen", 0, settingsFile.c_str()) == 1;
  int size = GetPrivateProfileIntW(L"Launcher", L"WindowSize", 0, settingsFile.c_str());
  settings.size = size >= 0 && size < 5 ? size : 0;
  int effect = GetPrivateProfileIntW(L"Launcher", L"PostEffect", 0, settingsFile.c_str());
  settings.effect = effect >= 0 && effect < 3 ? effect : 0;
  int aniso = GetPrivateProfileIntW(L"Launcher", L"Aniso", 2, settingsFile.c_str());
  settings.aniso = aniso >= 0 && aniso < 5 ? aniso : 2;
  settings.asyncShaders = GetPrivateProfileIntW(L"Launcher", L"AsyncShaders", 1, settingsFile.c_str()) != 0;
  settings.show = GetPrivateProfileIntW(L"Launcher", L"Show", 1, settingsFile.c_str()) != 0;
}
void SaveSettings() {
  // UTF-16 preserves game paths containing non-ASCII characters.
  std::wstring data = L"[Launcher]\r\nGameFolder=" + settings.folder +
      L"\r\nFullscreen=" + std::to_wstring(settings.mode) +
      L"\r\nWindowSize=" + std::to_wstring(settings.size) +
      L"\r\nPostEffect=" + std::to_wstring(settings.effect) +
      L"\r\nAniso=" + std::to_wstring(settings.aniso) +
      L"\r\nAsyncShaders=" + (settings.asyncShaders ? L"1" : L"0") +
      L"\r\nShow=" + (settings.show ? L"1" : L"0") + L"\r\n";
  std::ofstream output(settingsFile, std::ios::binary | std::ios::trunc);
  const unsigned char bom[] = {0xff, 0xfe};
  output.write(reinterpret_cast<const char*>(bom), sizeof(bom));
  output.write(reinterpret_cast<const char*>(data.data()), data.size() * sizeof(wchar_t));
  output.close();
  if (!output) throw std::runtime_error("settings write failed");
}
std::wstring Sha256(const fs::path& file) {
  struct Hash {
    BCRYPT_ALG_HANDLE algorithm{}; BCRYPT_HASH_HANDLE handle{};
    ~Hash() { if(handle) BCryptDestroyHash(handle); if(algorithm) BCryptCloseAlgorithmProvider(algorithm,0); }
  } hash;
  auto check = [](NTSTATUS status) { if (status < 0) throw std::runtime_error("SHA-256 failed"); };
  check(BCryptOpenAlgorithmProvider(&hash.algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0));
  check(BCryptCreateHash(hash.algorithm, &hash.handle, nullptr, 0, nullptr, 0, 0));
  std::ifstream input(file, std::ios::binary);
  if (!input) throw std::runtime_error("Cannot open XEX");
  std::array<char, 65536> buffer{};
  while (input.read(buffer.data(), buffer.size()) || input.gcount())
    check(BCryptHashData(hash.handle, reinterpret_cast<PUCHAR>(buffer.data()), static_cast<ULONG>(input.gcount()), 0));
  if (!input.eof()) throw std::runtime_error("Cannot read XEX");
  std::array<unsigned char, 32> digest{};
  check(BCryptFinishHash(hash.handle, digest.data(), static_cast<ULONG>(digest.size()), 0));
  std::wstring result;
  for (auto byte : digest) { result += L"0123456789abcdef"[byte >> 4]; result += L"0123456789abcdef"[byte & 15]; }
  return result;
}
std::wstring Validate(const fs::path& folder) {
  std::error_code ec;
  auto xex = folder / L"default.xex";
  if (!fs::is_regular_file(xex, ec)) return ui->errMissingXex;
  if (fs::file_size(xex, ec) != kXexSize || ec || Sha256(xex) != kXexHash)
    return ui->errBadXex;
  for (const auto& file : kRequiredFiles) {
    if (fs::file_size(folder / file.name, ec) != file.size || ec)
      return ui->errBadFile + std::wstring(file.name) + ui->errBadFileHint;
  }
  return L"";
}

// --- Xbox 360 disc image (XDVDFS) support --------------------------------
//
// The runtime requires a real folder with default.xex, so an .iso selection
// is validated in place (streaming the XEX hash from the image) and then
// extracted once to a local cache. The image is a raw game partition dump:
// a 20-byte "MICROSOFT*XBOX*MEDIA" tag at byte 0x10000 of the partition,
// with the root directory table sector (u32 LE) at 0x14. Sectors are 2048
// bytes and the partition starts at a known offset per disc layout.
struct UserError { std::wstring message; };
bool IsIsoPath(const fs::path& path) {
  std::error_code ec;
  return fs::is_regular_file(path, ec) && _wcsicmp(path.extension().c_str(), L".iso") == 0;
}
struct IsoFileEntry { std::wstring path; uint64_t sector; uint64_t size; };
struct IsoImage {
  std::ifstream file;
  uint64_t base = 0;              // game partition byte offset inside the image
  uint32_t rootSector = 0, rootSize = 0;
};
bool OpenIsoImage(const fs::path& path, IsoImage& image) {
  image.file.open(path, std::ios::binary);
  if (!image.file) throw std::runtime_error("cannot open ISO");
  static const char kMagic[21] = "MICROSOFT*XBOX*MEDIA";
  static const size_t kMagicLength = 20;
  // Trimmed/plain xiso, XGD2, XGD3 and original-Xbox redump partition offsets.
  static const uint64_t kPartitionOffsets[] = {0, 0x0FD90000ull, 0x02080000ull, 0x18300000ull};
  char sector[2048]{};
  for (uint64_t candidate : kPartitionOffsets) {
    image.file.clear();
    image.file.seekg(candidate + 0x10000, std::ios::beg);
    if (!image.file.read(sector, sizeof(sector))) continue;
    if (memcmp(sector, kMagic, kMagicLength) || memcmp(sector + 0x7EC, kMagic, kMagicLength)) continue;
    auto rd32 = [&sector](size_t offset) {
      return static_cast<uint32_t>(static_cast<unsigned char>(sector[offset])) |
             static_cast<uint32_t>(static_cast<unsigned char>(sector[offset + 1])) << 8 |
             static_cast<uint32_t>(static_cast<unsigned char>(sector[offset + 2])) << 16 |
             static_cast<uint32_t>(static_cast<unsigned char>(sector[offset + 3])) << 24;
    };
    uint32_t rootSector = rd32(0x14), rootSize = rd32(0x18);
    if (!rootSector || !rootSize || rootSize % 2048) continue;
    image.base = candidate; image.rootSector = rootSector; image.rootSize = rootSize;
    return true;
  }
  return false;
}
std::vector<IsoFileEntry> ListIsoFiles(IsoImage& image) {
  std::vector<IsoFileEntry> files;
  auto walk = [&](auto&& self, uint32_t tableSector, uint32_t tableSize,
                  const std::wstring& prefix, int depth) -> void {
    if (depth > 32) throw std::runtime_error("ISO directory too deep");
    std::vector<char> table(tableSize);
    image.file.clear();
    image.file.seekg(image.base + static_cast<uint64_t>(tableSector) * 2048, std::ios::beg);
    if (!image.file.read(table.data(), static_cast<std::streamsize>(table.size())))
      throw std::runtime_error("cannot read ISO directory");
    auto rd16 = [&table](size_t offset) {
      return static_cast<uint16_t>(static_cast<unsigned char>(table[offset]) |
                                   static_cast<unsigned char>(table[offset + 1]) << 8);
    };
    auto rd32 = [&table](size_t offset) {
      return static_cast<uint32_t>(static_cast<unsigned char>(table[offset])) |
             static_cast<uint32_t>(static_cast<unsigned char>(table[offset + 1])) << 8 |
             static_cast<uint32_t>(static_cast<unsigned char>(table[offset + 2])) << 16 |
             static_cast<uint32_t>(static_cast<unsigned char>(table[offset + 3])) << 24;
    };
    auto valid = [&](size_t offset) -> bool {
      if (offset + 14 > table.size()) return false;
      unsigned char attributes = static_cast<unsigned char>(table[offset + 12]);
      unsigned char nameLength = static_cast<unsigned char>(table[offset + 13]);
      // Padding slots are filled with 0xFF.
      if (attributes == 0xFF && nameLength == 0xFF) return false;
      if (nameLength == 0 || offset + 14 + nameLength > table.size()) return false;
      for (int i = 0; i < nameLength; ++i) {
        unsigned char ch = static_cast<unsigned char>(table[offset + 14 + i]);
        if (ch < 0x20 || ch > 0x7E) return false;  // names are printable ASCII
      }
      return true;
    };
    // The tree root is the first record in the table (same convention as
    // extract-xiso); left/right links are dwords from the table start,
    // where 0 or 0xFFFF means no child.
    if (table.size() < 14 || !valid(0)) return;  // empty or malformed table
    auto visit = [&](auto&& visit, size_t offset, const std::wstring& path) -> void {
      if (!valid(offset)) return;
      uint16_t left = rd16(offset), right = rd16(offset + 2);
      uint32_t sector = rd32(offset + 4), size = rd32(offset + 8);
      unsigned char attributes = static_cast<unsigned char>(table[offset + 12]);
      unsigned char nameLength = static_cast<unsigned char>(table[offset + 13]);
      std::wstring name(nameLength, 0);
      for (int i = 0; i < nameLength; ++i) name[i] = static_cast<wchar_t>(static_cast<unsigned char>(table[offset + 14 + i]));
      std::wstring full = path.empty() ? name : path + L"\\" + name;
      if (attributes & 0x10) {
        if (sector != 0xFFFFFFFFu && size != 0 && size <= 0x1000000u)
          self(self, sector, size, full, 0);
      } else {
        files.push_back({full, sector, size});
      }
      if (left != 0 && left != 0xFFFF) visit(visit, static_cast<size_t>(left) * 4, path);
      if (right != 0 && right != 0xFFFF) visit(visit, static_cast<size_t>(right) * 4, path);
    };
    visit(visit, 0, prefix);
  };
  walk(walk, image.rootSector, image.rootSize, L"", 0);
  return files;
}
const IsoFileEntry* FindIsoFile(const std::vector<IsoFileEntry>& files, const wchar_t* name) {
  for (const auto& entry : files) if (_wcsicmp(entry.path.c_str(), name) == 0) return &entry;
  return nullptr;
}
std::wstring Sha256FromIso(IsoImage& image, uint64_t sector, uint64_t size) {
  struct Hash {
    BCRYPT_ALG_HANDLE algorithm{}; BCRYPT_HASH_HANDLE handle{};
    ~Hash() { if(handle) BCryptDestroyHash(handle); if(algorithm) BCryptCloseAlgorithmProvider(algorithm,0); }
  } hash;
  auto check = [](NTSTATUS status) { if (status < 0) throw std::runtime_error("SHA-256 failed"); };
  check(BCryptOpenAlgorithmProvider(&hash.algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0));
  check(BCryptCreateHash(hash.algorithm, &hash.handle, nullptr, 0, nullptr, 0, 0));
  auto& input = image.file;
  input.clear();
  input.seekg(image.base + sector * 2048, std::ios::beg);
  if (!input) throw std::runtime_error("cannot seek ISO");
  std::array<char, 65536> buffer{};
  while (size) {
    auto chunk = static_cast<size_t>(std::min<uint64_t>(buffer.size(), size));
    if (!input.read(buffer.data(), static_cast<std::streamsize>(chunk))) throw std::runtime_error("cannot read ISO");
    check(BCryptHashData(hash.handle, reinterpret_cast<PUCHAR>(buffer.data()), static_cast<ULONG>(chunk), 0));
    size -= chunk;
  }
  std::array<unsigned char, 32> digest{};
  check(BCryptFinishHash(hash.handle, digest.data(), static_cast<ULONG>(digest.size()), 0));
  std::wstring result;
  for (auto byte : digest) { result += L"0123456789abcdef"[byte >> 4]; result += L"0123456789abcdef"[byte & 15]; }
  return result;
}
std::wstring ValidateIsoImage(const fs::path& iso) {
  IsoImage image;
  if (!OpenIsoImage(iso, image)) return ui->errNoIso;
  auto files = ListIsoFiles(image);
  const IsoFileEntry* xex = FindIsoFile(files, L"default.xex");
  if (!xex || xex->size != kXexSize) return ui->errBadXex;
  if (Sha256FromIso(image, xex->sector, xex->size) != kXexHash) return ui->errBadXex;
  for (const auto& required : kRequiredFiles) {
    const IsoFileEntry* file = FindIsoFile(files, required.name);
    if (!file || file->size != required.size)
      return ui->errBadFile + std::wstring(required.name) + ui->errBadFileHint;
  }
  return L"";
}
void Pump(HWND window) {
  if (!window) return;
  MSG message{};
  while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
    if (!IsDialogMessageW(window, &message)) { TranslateMessage(&message); DispatchMessageW(&message); }
  }
}
// Extracts the whole image tree to the cache and returns the folder. The
// cache is keyed by ISO name and size and holds a marker with the source
// path, size and timestamp, so an unchanged ISO extracts only once.
fs::path EnsureIsoCache(const fs::path& iso, HWND window) {
  std::error_code ec;
  // Cache next to the launcher keeps the extracted game on the same volume
  // as the installation and avoids the ReXGlue runtime bug with non-ASCII
  // characters in %LOCALAPPDATA% paths (e.g. usernames with accents).
  fs::path cacheRoot = exeDir / L"game_cache";
  fs::create_directories(cacheRoot, ec);
  if (ec) {
    PWSTR local = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local))) throw std::runtime_error("user directory");
    cacheRoot = fs::path(local) / L"BakuganDOTCRecomp" / L"game_cache";
    CoTaskMemFree(local);
    ec.clear();
    fs::create_directories(cacheRoot, ec);
  }
  if (ec) throw std::runtime_error("cache directory");
  uint64_t isoSize = fs::file_size(iso, ec);
  if (ec) throw std::runtime_error("cannot stat ISO");
  auto stamp = fs::last_write_time(iso, ec).time_since_epoch().count();
  if (ec) throw std::runtime_error("cannot stat ISO");
  fs::path dest = cacheRoot / (iso.stem().wstring() + L"-" + std::to_wstring(isoSize));
  fs::path marker = dest / L"cache-source.txt";
  std::wstring expected = iso.wstring() + L"\n" + std::to_wstring(isoSize) + L"\n" + std::to_wstring(stamp) + L"\n";
  std::ifstream in(marker, std::ios::binary);
  if (in && fs::is_regular_file(dest / L"default.xex", ec)) {
    std::ostringstream storedStream;
    storedStream << in.rdbuf();
    const std::string stored = storedStream.str();
    if (!stored.empty() && stored.size() % sizeof(wchar_t) == 0) {
      std::wstring content(reinterpret_cast<const wchar_t*>(stored.data()), stored.size() / sizeof(wchar_t));
      if (content == expected) return dest;
    }
  }
  IsoImage image;
  if (!OpenIsoImage(iso, image)) throw UserError{ui->errNoIso};
  auto files = ListIsoFiles(image);
  uint64_t total = 0;
  for (const auto& entry : files) total += entry.size;
  ULARGE_INTEGER freeSpace{};
  if (GetDiskFreeSpaceExW(cacheRoot.root_name().c_str(), &freeSpace, nullptr, nullptr) &&
      freeSpace.QuadPart < static_cast<long long>(total) + 512ull * 1024 * 1024)
    throw UserError{ui->errNoSpace};
  fs::create_directories(dest, ec);
  if (ec) throw std::runtime_error("cache directory");
  std::ofstream markerFile;
  auto writeMarker = [&]() {
    markerFile.open(marker, std::ios::binary | std::ios::trunc);
    markerFile.write(reinterpret_cast<const char*>(expected.data()), static_cast<std::streamsize>(expected.size() * sizeof(wchar_t)));
    markerFile.close();
    if (!markerFile) throw std::runtime_error("cache marker write failed");
  };
  uint64_t pumped = 0;
  for (const auto& entry : files) {
    fs::path target = dest / entry.path;
    fs::create_directories(target.parent_path(), ec);
    if (ec) throw std::runtime_error("extract directory");
    image.file.clear();
    image.file.seekg(image.base + entry.sector * 2048, std::ios::beg);
    std::ofstream out(target, std::ios::binary | std::ios::trunc);
    if (!out) throw std::runtime_error("extract write");
    // Heap-allocated: a 4 MB stack array gets inlined into the caller frame
    // and can overflow the default stack reserve.
    std::vector<char> buffer(4 * 1024 * 1024);
    uint64_t remaining = entry.size;
    while (remaining) {
      auto chunk = static_cast<size_t>(std::min<uint64_t>(buffer.size(), remaining));
      if (!image.file.read(buffer.data(), static_cast<std::streamsize>(chunk))) throw std::runtime_error("extract read");
      if (!out.write(buffer.data(), static_cast<std::streamsize>(chunk))) throw std::runtime_error("extract write");
      remaining -= chunk; pumped += chunk;
      if (pumped >= 64ull * 1024 * 1024) { Pump(window); pumped = 0; }
    }
  }
  writeMarker();
  return dest;
}

// Windows command-line quoting: preserves backslashes preceding quotes/end.
std::wstring Quote(const std::wstring& value) {
  std::wstring result = L"\""; unsigned slashes = 0;
  for (wchar_t c : value) {
    if (c == L'\\') { ++slashes; continue; }
    result.append(c == L'\"' ? slashes * 2 + 1 : slashes, L'\\');
    slashes = 0; result += c;
  }
  result.append(slashes * 2, L'\\'); return result + L"\"";
}
bool Launch(HWND window) {
  try {
    // Anisotropic filtering: index 0 leaves the plugin default untouched.
    static const int kAnisoOverride[] = {0, 2, 3, 4, 5};
    std::wstring anisoFlag;
    if (settings.aniso > 0)
      anisoFlag = L" --anisotropic_override=" + std::to_wstring(kAnisoOverride[settings.aniso]);
    fs::path gameRoot = settings.folder;
    if (IsIsoPath(gameRoot)) {
      auto problem = ValidateIsoImage(gameRoot);
      if (!problem.empty()) { Error(window, problem); return false; }
      if (window) {
        SetWindowTextW(GetDlgItem(window, IDOK), ui->extracting);
        SetCursor(LoadCursorW(nullptr, IDC_WAIT));
      }
      try { gameRoot = EnsureIsoCache(gameRoot, window); }
      catch (...) {
        if (window) { SetWindowTextW(GetDlgItem(window, IDOK), ui->play); SetCursor(LoadCursorW(nullptr, IDC_ARROW)); }
        throw;
      }
      if (window) { SetWindowTextW(GetDlgItem(window, IDOK), ui->play); SetCursor(LoadCursorW(nullptr, IDC_ARROW)); }
      problem = Validate(gameRoot);
      if (!problem.empty()) { Error(window, problem); return false; }
    } else {
      auto problem = Validate(settings.folder);
      if (!problem.empty()) { Error(window, problem); return false; }
    }
    for (const auto* file : {L"bakugandotc.exe", L"rexruntime.dll", L"rexgpu-xenos.dll"}) {
      if (!fs::is_regular_file(exeDir / file)) { Error(window, ui->errIncompletePackage + std::wstring(file)); return false; }
    }
    SaveSettings();
    auto game = exeDir / L"bakugandotc.exe";
    std::wstring command = Quote(game.wstring()) + L" --game_data_root=" + Quote(gameRoot.wstring()) +
        L" --gpu_plugin=xenos --fullscreen=" + (settings.mode ? L"true" : L"false") +
        L" --window_width=" + std::to_wstring(widths[settings.size]) +
        L" --window_height=" + std::to_wstring(heights[settings.size]) +
        L" --resolution_scale=" + std::to_wstring(scales[settings.size]) +
        L" --draw_resolution_scale_x=" + std::to_wstring(scales[settings.size]) +
        L" --draw_resolution_scale_y=" + std::to_wstring(scales[settings.size]) +
        L" --swap_post_effect=" + effects[settings.effect] +
        L" --async_shader_compilation=" + (settings.asyncShaders ? L"1" : L"0") +
        anisoFlag + L" --log_level=info";
    STARTUPINFOW startup{sizeof(startup)}; PROCESS_INFORMATION process{};
    if (!CreateProcessW(game.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr,
                        exeDir.c_str(), &startup, &process)) {
      Error(window, ui->errLaunchFailed + std::to_wstring(GetLastError()) + ui->errLaunchFailedHint);
      return false;
    }
    CloseHandle(process.hThread); CloseHandle(process.hProcess); return true;
  } catch (const std::exception&) {
    Error(window, ui->errReadWrite);
    return false;
  }
}
void Browse(HWND window) {
  IFileDialog* picker = nullptr;
  if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&picker)))) return;
  DWORD options{}; picker->GetOptions(&options);
  // File mode: picking default.xex selects its parent folder, and an .iso
  // selects the disc image directly. A folder path can still be typed or
  // pasted into the text box.
  picker->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST);
  static const COMDLG_FILTERSPEC kFilters[] = {
      {L"default.xex / ISO", L"*.iso;default.xex"},
      {L"Imagen ISO", L"*.iso"},
      {L"default.xex", L"default.xex"},
  };
  picker->SetFileTypes(ARRAYSIZE(kFilters), kFilters);
  picker->SetTitle(ui->browseTitle);
  if (SUCCEEDED(picker->Show(window))) {
    IShellItem* item = nullptr;
    if (SUCCEEDED(picker->GetResult(&item))) {
      PWSTR path = nullptr;
      if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
        fs::path selected(path);
        SetWindowTextW(folderEdit, _wcsicmp(selected.filename().c_str(), L"default.xex") == 0
                                       ? selected.parent_path().c_str() : path);
        CoTaskMemFree(path);
      }
      item->Release();
    }
  }
  picker->Release();
}
HWND Control(HWND parent, const wchar_t* type, const wchar_t* text, DWORD style,
             int x, int y, int width, int height, int id = 0) {
  auto control = CreateWindowExW(0, type, text, WS_CHILD | WS_VISIBLE | style, Scale(x), Scale(y),
      Scale(width), Scale(height), parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
  SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE); return control;
}
LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
  switch (message) {
  case WM_ERASEBKGND:
    return 1;  // el fondo se pinta en WM_PAINT (sin parpadeo)
  case WM_PAINT: {
    PAINTSTRUCT paint;
    HDC dc = BeginPaint(window, &paint);
    RECT rect;
    GetClientRect(window, &rect);
    const COLORREF kBackground = RGB(16, 19, 24), kText = RGB(226, 226, 232),
                  kAccent = RGB(255, 122, 47), kSection = RGB(255, 138, 60),
                  kMuted = RGB(122, 128, 140);
    HBRUSH background = CreateSolidBrush(kBackground);
    FillRect(dc, &rect, background);
    DeleteObject(background);
    SetBkMode(dc, TRANSPARENT);
    HFONT selected = nullptr;
    // Cabecera: icono + título + subtítulo
    if (appIcon)
      DrawIconEx(dc, Scale(24), Scale(16), appIcon, Scale(52), Scale(52), 0, nullptr, DI_NORMAL);
    selected = static_cast<HFONT>(SelectObject(dc, fontTitle));
    SetTextColor(dc, RGB(245, 245, 248));
    RECT titleRect{Scale(92), Scale(14), rect.right, Scale(52)};
    DrawTextW(dc, L"Bakugan: Defenders of the Core", -1, &titleRect, DT_SINGLELINE | DT_LEFT | DT_VCENTER);
    SelectObject(dc, fontSmall);
    SetTextColor(dc, kAccent);
    RECT subtitleRect{Scale(94), Scale(54), rect.right, Scale(80)};
    DrawTextW(dc, ui->subtitle, -1, &subtitleRect, DT_SINGLELINE | DT_LEFT | DT_VCENTER);
    // Línea de acento degradada (rojo Bakugan → naranja) bajo la cabecera
    {
      const int slices = 64;
      int y = Scale(88), height = Scale(3), width = rect.right;
      for (int i = 0; i < slices; ++i) {
        float t = i / float(slices - 1);
        HBRUSH slice = CreateSolidBrush(RGB(226 + int((255 - 226) * t),
                                              54 + int((122 - 54) * t),
                                              54 + int((47 - 54) * t)));
        RECT piece{width * i / slices, y, width * (i + 1) / slices, y + height};
        FillRect(dc, &piece, slice);
        DeleteObject(slice);
      }
    }
    // Etiquetas de sección
    selected = static_cast<HFONT>(SelectObject(dc, fontSection));
    SetTextColor(dc, kSection);
    const struct { const wchar_t* text; int y; } sections[] = {
        {ui->sectionGame, 100}, {ui->sectionDisplay, 192}, {ui->sectionGfx, 306}};
    for (const auto& section : sections) {
      RECT labelRect{Scale(24), Scale(section.y), rect.right, Scale(section.y + 20)};
      DrawTextW(dc, section.text, -1, &labelRect, DT_SINGLELINE | DT_LEFT | DT_VCENTER);
    }
    // Pie con la versión
    SelectObject(dc, fontSmall);
    SetTextColor(dc, kMuted);
    RECT footRect{Scale(24), rect.bottom - Scale(26), rect.right, rect.bottom};
    DrawTextW(dc, kVersion, -1, &footRect, DT_SINGLELINE | DT_LEFT | DT_VCENTER);
    SelectObject(dc, selected);
    EndPaint(window, &paint);
    return 0;
  }
  case WM_CTLCOLORSTATIC: {
    // Etiquetas y parte de texto de los combobox: texto claro sobre el fondo pintado.
    HDC dc = reinterpret_cast<HDC>(wparam);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(226, 226, 232));
    return reinterpret_cast<LRESULT>(GetStockObject(NULL_BRUSH));
  }
  case WM_CTLCOLORBTN: {
    // Casillas (controles clásicos): texto claro sobre fondo oscuro.
    HDC dc = reinterpret_cast<HDC>(wparam);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(226, 226, 232));
    static HBRUSH dark = CreateSolidBrush(RGB(16, 19, 24));
    return reinterpret_cast<LRESULT>(dark);
  }
  case WM_CTLCOLOREDIT: {
    HDC dc = reinterpret_cast<HDC>(wparam);
    SetTextColor(dc, RGB(20, 20, 24));
    SetBkColor(dc, RGB(250, 250, 252));
    static HBRUSH light = CreateSolidBrush(RGB(250, 250, 252));
    return reinterpret_cast<LRESULT>(light);
  }
  case WM_CTLCOLORLISTBOX: {
    HDC dc = reinterpret_cast<HDC>(wparam);
    SetTextColor(dc, RGB(20, 20, 24));
    SetBkColor(dc, RGB(250, 250, 252));
    static HBRUSH light = CreateSolidBrush(RGB(250, 250, 252));
    return reinterpret_cast<LRESULT>(light);
  }
  case WM_DRAWITEM: {
    // Botón «Jugar» con acento Bakugan.
    const auto* item = reinterpret_cast<const DRAWITEMSTRUCT*>(lparam);
    if (item->CtlID != IDOK) break;
    HDC dc = item->hDC;
    RECT rect = item->rcItem;
    bool pressed = (item->itemState & ODS_SELECTED) != 0;
    HBRUSH fill = CreateSolidBrush(pressed ? RGB(176, 30, 30) : RGB(226, 54, 54));
    HBRUSH edge = CreateSolidBrush(RGB(255, 122, 47));
    HRGN region = CreateRoundRectRgn(rect.left, rect.top, rect.right + 1, rect.bottom + 1, Scale(10), Scale(10));
    FillRgn(dc, region, fill);
    FrameRgn(dc, region, edge, 2, 2);
    SetBkMode(dc, TRANSPARENT);
    HFONT previous = static_cast<HFONT>(SelectObject(dc, fontPlay));
    SetTextColor(dc, RGB(255, 255, 255));
    DrawTextW(dc, ui->play, -1, &rect, DT_SINGLELINE | DT_CENTER | DT_VCENTER);
    SelectObject(dc, previous);
    DeleteObject(region);
    DeleteObject(fill);
    DeleteObject(edge);
    return TRUE;
  }
  case WM_CREATE: {
    // Juego
    Control(window,L"STATIC",ui->folderLabel,0,24,124,600,22);
    folderEdit = Control(window,L"EDIT",settings.folder.c_str(),WS_BORDER|WS_TABSTOP|ES_AUTOHSCROLL,24,146,532,30);
    Control(window,L"BUTTON",ui->browse,WS_TABSTOP,566,145,90,32,101);
    // Pantalla
    Control(window,L"STATIC",ui->displayLabel,0,24,214,300,22);
    modeBox = Control(window,L"COMBOBOX",L"",WS_TABSTOP|CBS_DROPDOWNLIST,24,236,310,160,102);
    SendMessageW(modeBox,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(ui->windowed));
    SendMessageW(modeBox,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(ui->fullscreen));
    SendMessageW(modeBox,CB_SETCURSEL,settings.mode,0);
    // El selector de tamaño también aplica en pantalla completa: elige la
    // resolución interna Xenos independientemente del modo.
    Control(window,L"STATIC",ui->sizeLabel,0,344,214,300,22);
    sizeBox = Control(window,L"COMBOBOX",L"",WS_TABSTOP|CBS_DROPDOWNLIST,344,236,312,180,103);
    for (const auto* size : sizes) SendMessageW(sizeBox,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(size));
    SendMessageW(sizeBox,CB_SETCURSEL,settings.size,0);
    Control(window,L"STATIC",ui->sizeNote,0,24,272,632,22);
    // Mejoras gráficas
    Control(window,L"STATIC",ui->effectLabel,0,24,330,300,22);
    effectBox = Control(window,L"COMBOBOX",L"",WS_TABSTOP|CBS_DROPDOWNLIST,24,352,310,140,104);
    for (const auto* effect : {ui->effectOff, L"FXAA", L"FXAA Extreme"})
      SendMessageW(effectBox,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(effect));
    SendMessageW(effectBox,CB_SETCURSEL,settings.effect,0);
    Control(window,L"STATIC",ui->afLabel,0,344,330,300,22);
    afBox = Control(window,L"COMBOBOX",L"",WS_TABSTOP|CBS_DROPDOWNLIST,344,352,312,160,106);
    for (const auto* option : ui->afOptions)
      SendMessageW(afBox,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(option));
    SendMessageW(afBox,CB_SETCURSEL,settings.aniso,0);
    Control(window,L"STATIC",ui->effectNote,0,24,386,632,22);
    asyncBox = Control(window,L"BUTTON",ui->asyncShadersLabel,WS_TABSTOP|BS_AUTOCHECKBOX,24,414,600,24,108);
    SendMessageW(asyncBox,BM_SETCHECK,settings.asyncShaders ? BST_CHECKED : BST_UNCHECKED,0);
    rememberBox = Control(window,L"BUTTON",ui->showAtStartup,WS_TABSTOP|BS_AUTOCHECKBOX,24,446,600,24,105);
    SendMessageW(rememberBox,BM_SETCHECK,settings.show ? BST_CHECKED : BST_UNCHECKED,0);
    Control(window,L"STATIC",ui->showAtStartupNote,0,24,472,632,22);
    Control(window,L"BUTTON",ui->play,WS_TABSTOP|BS_OWNERDRAW,24,502,632,52,IDOK);
    return 0;
  }
  case WM_COMMAND:
    if (LOWORD(wparam)==101) Browse(window);
    if (LOWORD(wparam)==IDOK) {
      settings.folder=Text(folderEdit);
      settings.mode=static_cast<int>(SendMessageW(modeBox,CB_GETCURSEL,0,0));
      settings.size=static_cast<int>(SendMessageW(sizeBox,CB_GETCURSEL,0,0));
      settings.effect=static_cast<int>(SendMessageW(effectBox,CB_GETCURSEL,0,0));
      settings.aniso=static_cast<int>(SendMessageW(afBox,CB_GETCURSEL,0,0));
      settings.asyncShaders=SendMessageW(asyncBox,BM_GETCHECK,0,0)==BST_CHECKED;
      settings.show=SendMessageW(rememberBox,BM_GETCHECK,0,0)==BST_CHECKED;
      if(Launch(window)) DestroyWindow(window);
    }
    return 0;
  case WM_DESTROY: PostQuitMessage(0); return 0;
  }
  return DefWindowProcW(window,message,wparam,lparam);
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int show) {
  // Headless validation must not open windows or write user settings.
  int argumentCount=0; auto arguments=CommandLineToArgvW(GetCommandLineW(),&argumentCount);
  bool configure=false;
  std::wstring language;
  for(int i=1;arguments && i<argumentCount;++i) {
    std::wstring argument=arguments[i];
    if(argument.rfind(L"--lang=",0)==0) language=argument.substr(7);
    else if(argument==L"--lang" && i+1<argumentCount) language=arguments[i+1];
  }
  SelectLanguage(language);
  for(int i=1;arguments && i<argumentCount;++i) {
    if(std::wstring(arguments[i])==L"--configure") configure=true;
    if(std::wstring(arguments[i])==L"--extract") {
      // Test/maintenance helper: extract a disc image to a folder headlessly.
      int status=0;
      try {
        if(i+2>=argumentCount) throw std::runtime_error("missing arguments");
        fs::path iso=arguments[i+1], destination=arguments[i+2];
        IsoImage image;
        if(!OpenIsoImage(iso,image)) throw std::runtime_error("not an XDVDFS image");
        auto files=ListIsoFiles(image);
        std::error_code ec;
        for(const auto& entry:files) {
          fs::path target=destination/entry.path;
          fs::create_directories(target.parent_path(),ec);
          image.file.clear();
          image.file.seekg(image.base+entry.sector*2048,std::ios::beg);
          std::ofstream out(target,std::ios::binary|std::ios::trunc);
          if(!out) throw std::runtime_error("extract write");
          std::vector<char> buffer(4 * 1024 * 1024);
          uint64_t remaining=entry.size;
          while(remaining) {
            auto chunk=static_cast<size_t>(std::min<uint64_t>(buffer.size(),remaining));
            if(!image.file.read(buffer.data(),static_cast<std::streamsize>(chunk))) throw std::runtime_error("extract read");
            if(!out.write(buffer.data(),static_cast<std::streamsize>(chunk))) throw std::runtime_error("extract write");
            remaining-=chunk;
          }
        }
      } catch(const UserError&) { status=2; }
      catch(const std::exception&) { status=3; }
      LocalFree(arguments); return status;
    }
    if(std::wstring(arguments[i])==L"--validate") {
      int status=2;
      try {
        if(i+1<argumentCount) {
          fs::path target=arguments[i+1];
          status=(IsIsoPath(target)?ValidateIsoImage(target):Validate(target)).empty()?0:2;
        }
      }
      catch(const std::exception&) { status=3; }
      LocalFree(arguments); return status;
    }
  }
  if(arguments) LocalFree(arguments);
  SetProcessDPIAware();
  HRESULT com=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
  int result = 0;
  try {
    std::vector<wchar_t> module(32768);
    if (!GetModuleFileNameW(nullptr,module.data(),static_cast<DWORD>(module.size()))) throw std::runtime_error("module path");
    exeDir=fs::path(module.data()).parent_path();
    PWSTR local=nullptr;
    if(FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&local))) throw std::runtime_error("user directory");
    fs::path userDir=fs::path(local)/L"BakuganDOTCRecomp"; CoTaskMemFree(local);
    fs::create_directories(userDir); settingsFile=userDir/L"launcher.ini"; LoadSettings();
    if(!configure && !settings.show && Launch(nullptr)) { }
    else {
      HDC screen=GetDC(nullptr); dpi=GetDeviceCaps(screen,LOGPIXELSX); ReleaseDC(nullptr,screen);
      font=CreateFontW(-Scale(16),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
      fontTitle=CreateFontW(-Scale(30),0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
      fontSection=CreateFontW(-Scale(15),0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
      fontSmall=CreateFontW(-Scale(13),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
      fontPlay=CreateFontW(-Scale(19),0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
      appIcon=static_cast<HICON>(LoadImageW(instance,MAKEINTRESOURCEW(1),IMAGE_ICON,Scale(52),Scale(52),LR_DEFAULTCOLOR));
      WNDCLASSW type{}; type.lpfnWndProc=WindowProc; type.hInstance=instance;
      type.lpszClassName=L"BakuganDOTCLauncher"; type.hCursor=LoadCursorW(nullptr,IDC_ARROW);
      type.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(1));
      type.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_WINDOW+1); RegisterClassW(&type);
      RECT area{0,0,Scale(680),Scale(600)}; DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;
      AdjustWindowRect(&area,style,FALSE);
      HWND window=CreateWindowExW(0,type.lpszClassName,ui->windowTitle,style,CW_USEDEFAULT,CW_USEDEFAULT,
          area.right-area.left,area.bottom-area.top,nullptr,nullptr,instance,nullptr);
      if(!window) throw std::runtime_error("window creation");
      ShowWindow(window,show); MSG message{};
      while(GetMessageW(&message,nullptr,0,0)>0) {
        if(!IsDialogMessageW(window,&message)) {TranslateMessage(&message);DispatchMessageW(&message);}
      }
      DeleteObject(font); DeleteObject(fontTitle); DeleteObject(fontSection);
      DeleteObject(fontSmall); DeleteObject(fontPlay);
      if (appIcon) DestroyIcon(appIcon);
    }
  } catch(const std::exception&) { Error(nullptr,ui->errInit); result=1; }
  if(SUCCEEDED(com)) CoUninitialize(); return result;
}
