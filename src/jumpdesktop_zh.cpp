// Jump Desktop CN - Native x64 Qt5 Runtime Localization Engine
// Zero modification to official JumpClient.exe / Qt5 DLLs.
// Hooks Qt5 translation & widget IAT entries, supports external JSON hot-reload,
// live EN/ZH switching, hot-injection widget-tree sweeping, and untranslated logging.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <algorithm>
#include <atomic>

namespace {

// ============================================================================
// Qt 5.15 x64 MSVC ABI Raw Types (verified against Qt5Core.dll 5.15.16.0)
// ============================================================================

struct QArrayData {
    int32_t ref;
    int32_t size;
    uint32_t alloc;
    uint32_t pad;
    int64_t offset;
};

struct QStringRaw {
    QArrayData* d;
};

struct QListDataRaw {
    struct Data {
        int32_t ref;
        int32_t alloc;
        int32_t begin;
        int32_t end;
        void* array[1];
    };
    Data* d;
};

// Qt5Core function pointer types
using FnQStringFromUtf8 = QStringRaw* (*)(QStringRaw* outRet, const char* str, int size);
using FnQStringDtor = void (*)(QStringRaw* self);
using FnQListDispose = void (*)(QListDataRaw::Data* d);
using FnQObjectInherits = bool (*)(const void* self, const char* className);
using FnQMetaObjectClassName = const char* (*)(const void* metaObj);

using FnQCoreAppTranslate = QStringRaw* (*)(QStringRaw* outRet, const char* ctx, const char* src, const char* disamb, int n);
using FnQMetaObjectTr = QStringRaw* (*)(const void* self, QStringRaw* outRet, const char* src, const char* disamb, int n);
using FnQObjectTr = QStringRaw* (*)(QStringRaw* outRet, const char* src, const char* disamb, int n);

// Qt5Widgets / Qt5Gui function pointer types for hooks
using FnVoidSelfQStr = void (*)(void* self, const QStringRaw* text);
using FnPtrSelfQStr = void* (*)(void* self, const QStringRaw* text);
using FnPtrSelfQStrInt = void* (*)(void* self, const QStringRaw* text, int arg);
using FnVoidSelfIntQStr = void (*)(void* self, int idx, const QStringRaw* text);
using FnIntSelfPtrQStr = int (*)(void* self, void* w, const QStringRaw* text);
using FnVoidSelfQStrPtr = void (*)(void* self, const QStringRaw* text, const void* arg);
using FnQLabelCtor = void* (*)(void* self, const QStringRaw* text, void* parent, int flags);
using FnQCheckBoxCtor = void* (*)(void* self, const QStringRaw* text, void* parent);
using FnQMsgBoxStatic = int (*)(void* parent, const QStringRaw* title, const QStringRaw* text, int buttons, int defaultBtn);
using FnQInputDialogGetText = QStringRaw* (*)(QStringRaw* outRet, void* parent, const QStringRaw* title, const QStringRaw* label,
                                              int echoMode, const QStringRaw* text, bool* ok, int flags, int inputHints);
using FnQFileDialogCtor = void* (*)(void* self, void* parent, const QStringRaw* caption, const QStringRaw* dir, const QStringRaw* filter);
using FnQFileDialogGetSave = QStringRaw* (*)(QStringRaw* outRet, void* parent, const QStringRaw* caption, const QStringRaw* dir,
                                             const QStringRaw* filter, QStringRaw* selectedFilter, int options);
using FnQFileDialogGetOpenNames = void* (*)(void* outRet, void* parent, const QStringRaw* caption, const QStringRaw* dir,
                                            const QStringRaw* filter, QStringRaw* selectedFilter, int options);
using FnQPainterDrawText = void (*)(void* self, const void* rectF, const QStringRaw* text, const void* option);

// Qt5Widgets getters for live widget-tree sweeping
using FnQAppAllWidgets = QListDataRaw* (*)(QListDataRaw* outRet);
using FnQWidgetActions = QListDataRaw* (*)(const void* self, QListDataRaw* outRet);
using FnQStrGetter0 = QStringRaw* (*)(const void* self, QStringRaw* outRet);
using FnQStrGetter1 = QStringRaw* (*)(const void* self, QStringRaw* outRet, int index);
using FnIntGetter0 = int (*)(const void* self);
using FnPtrGetter0 = void* (*)(const void* self);
using FnPtrGetter1 = void* (*)(const void* self, int index);

// ============================================================================
// Resolved Qt5 API Table
// ============================================================================

struct QtApi {
    FnQStringFromUtf8 qstring_fromUtf8 = nullptr;
    FnQStringDtor qstring_dtor = nullptr;
    FnQListDispose qlist_dispose = nullptr;
    FnQObjectInherits qobject_inherits = nullptr;
    FnQMetaObjectClassName qmeta_className = nullptr;
    void** qcoreapp_self = nullptr;

    // Live sweep getters
    FnQAppAllWidgets qapp_allWidgets = nullptr;
    FnQWidgetActions qwidget_actions = nullptr;
    FnQStrGetter0 qwidget_windowTitle = nullptr;
    FnQStrGetter0 qwidget_toolTip = nullptr;
    FnPtrGetter0 qaction_menu = nullptr;
    FnQStrGetter0 qaction_text = nullptr;
    FnQStrGetter0 qaction_toolTip = nullptr;
    FnQStrGetter0 qmenu_title = nullptr;
    FnQStrGetter0 qlabel_text = nullptr;
    FnQStrGetter0 qbutton_text = nullptr;
    FnQStrGetter0 qgroup_title = nullptr;
    FnQStrGetter0 qlineedit_placeholder = nullptr;
    FnIntGetter0 qtab_count = nullptr;
    FnQStrGetter1 qtab_tabText = nullptr;
    FnIntGetter0 qcombo_count = nullptr;
    FnQStrGetter1 qcombo_itemText = nullptr;
    FnIntGetter0 qlistw_count = nullptr;
    FnPtrGetter1 qlistw_item = nullptr;
    FnQStrGetter0 qlistwi_text = nullptr;
    FnIntGetter0 qtablew_colCount = nullptr;
    FnPtrGetter1 qtablew_hHeaderItem = nullptr;
    FnQStrGetter0 qtablewi_text = nullptr;

    // Direct (unhooked) setters for live sweep
    FnVoidSelfQStr orig_QWidget_setWindowTitle = nullptr;
    FnVoidSelfQStr orig_QWidget_setToolTip = nullptr;
    FnVoidSelfQStr orig_QAction_setText = nullptr;
    FnVoidSelfQStr orig_QAction_setToolTip = nullptr;
    FnVoidSelfQStr orig_QMenu_setTitle = nullptr;
    FnVoidSelfQStr orig_QLabel_setText = nullptr;
    FnVoidSelfQStr orig_QAbstractButton_setText = nullptr;
    FnVoidSelfQStr orig_QGroupBox_setTitle = nullptr;
    FnVoidSelfQStr orig_QLineEdit_setPlaceholderText = nullptr;
    FnVoidSelfIntQStr orig_QTabWidget_setTabText = nullptr;
    FnVoidSelfIntQStr orig_QComboBox_setItemText = nullptr;
    FnVoidSelfQStr orig_QListWidgetItem_setText = nullptr;
    FnVoidSelfQStr orig_QTableWidgetItem_setText = nullptr;
};

QtApi g_qt;

// Original hooked function pointers
FnQCoreAppTranslate g_orig_QCoreApp_translate = nullptr;
FnQMetaObjectTr g_orig_QMetaObject_tr = nullptr;
FnQObjectTr g_orig_QObject_tr = nullptr;

FnVoidSelfQStr g_orig_QLabel_setText = nullptr;
FnQLabelCtor g_orig_QLabel_ctor = nullptr;
FnVoidSelfQStr g_orig_QAbstractButton_setText = nullptr;
FnQCheckBoxCtor g_orig_QCheckBox_ctor = nullptr;
FnVoidSelfQStr g_orig_QAction_setText = nullptr;
FnVoidSelfQStr g_orig_QAction_setToolTip = nullptr;
FnVoidSelfQStr g_orig_QMenu_setTitle = nullptr;
FnPtrSelfQStr g_orig_QMenu_addAction = nullptr;
FnPtrSelfQStr g_orig_QMenu_addMenu = nullptr;
FnVoidSelfQStr g_orig_QWidget_setWindowTitle = nullptr;
FnVoidSelfQStr g_orig_QWidget_setToolTip = nullptr;
FnVoidSelfQStr g_orig_QGroupBox_setTitle = nullptr;
FnIntSelfPtrQStr g_orig_QTabWidget_addTab = nullptr;
FnVoidSelfIntQStr g_orig_QTabWidget_setTabText = nullptr;
FnVoidSelfQStr g_orig_QLineEdit_setPlaceholderText = nullptr;
FnVoidSelfQStrPtr g_orig_QComboBox_addItem = nullptr;
FnVoidSelfIntQStr g_orig_QComboBox_setItemText = nullptr;
FnVoidSelfQStr g_orig_QListWidgetItem_setText = nullptr;
FnVoidSelfQStr g_orig_QTableWidgetItem_setText = nullptr;
FnVoidSelfQStr g_orig_QSpinBox_setSuffix = nullptr;
FnVoidSelfQStr g_orig_QMessageBox_setWindowTitle = nullptr;
FnVoidSelfQStr g_orig_QMessageBox_setText = nullptr;
FnVoidSelfQStr g_orig_QMessageBox_setInformativeText = nullptr;
FnPtrSelfQStrInt g_orig_QMessageBox_addButton = nullptr;
FnQMsgBoxStatic g_orig_QMessageBox_question = nullptr;
FnQMsgBoxStatic g_orig_QMessageBox_warning = nullptr;
FnQMsgBoxStatic g_orig_QMessageBox_critical = nullptr;
FnQInputDialogGetText g_orig_QInputDialog_getText = nullptr;
FnQFileDialogCtor g_orig_QFileDialog_ctor = nullptr;
FnQFileDialogGetSave g_orig_QFileDialog_getSaveFileName = nullptr;
FnQFileDialogGetOpenNames g_orig_QFileDialog_getOpenFileNames = nullptr;
FnPtrSelfQStr g_orig_QStandardItem_ctor = nullptr;
FnQPainterDrawText g_orig_QPainter_drawText = nullptr;
FnVoidSelfQStr g_orig_QTextDocument_setHtml = nullptr;

// ============================================================================
// Globals, Config, Dictionary & Logging
// ============================================================================

HMODULE g_selfModule = nullptr;
std::wstring g_baseDir;
SRWLOCK g_dictLock = SRWLOCK_INIT;
SRWLOCK g_logLock = SRWLOCK_INIT;
std::atomic<bool> g_enabled{true};
std::atomic<bool> g_logUntranslated{false};
std::atomic<bool> g_shutdown{false};
std::atomic<int> g_hooksInstalled{0};
thread_local bool g_inHook = false;

constexpr UINT WM_JUMP_ZH_SWEEP = WM_APP + 0x4A5A;

struct PatternRule {
    // Template split into literal parts around {1}, {2}, {3} placeholders
    // e.g. "Edit Monitor {1}" -> srcParts = ["Edit Monitor ", ""], srcSlots = [1]
    // dstTemplate = "编辑显示器 {1}"
    std::vector<std::string> srcParts;
    std::vector<int> srcSlots;
    std::string dstTemplate;
};

struct Dictionary {
    std::unordered_map<std::string, std::string> exact;
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> contexts;
    std::vector<PatternRule> patterns;
    uint64_t dictMtime = 0;
    uint64_t cfgMtime = 0;
};

Dictionary g_dict;
std::unordered_set<std::string> g_loggedUntranslated;

// Remember original English text for live EN/ZH toggle on GUI thread only
std::unordered_map<std::string, std::string> g_origTexts;

// ============================================================================
// UTF-8 / UTF-16 / File Helpers
// ============================================================================

std::string utf16ToUtf8(const uint16_t* data, int len) {
    if (!data || len <= 0) return {};
    int needed = WideCharToMultiByte(CP_UTF8, 0, reinterpret_cast<const wchar_t*>(data), len, nullptr, 0, nullptr, nullptr);
    if (needed <= 0) return {};
    std::string out(static_cast<size_t>(needed), '\0');
    WideCharToMultiByte(CP_UTF8, 0, reinterpret_cast<const wchar_t*>(data), len, &out[0], needed, nullptr, nullptr);
    return out;
}

std::string qstringToUtf8(const QStringRaw* qs) {
    if (!qs || !qs->d) return {};
    QArrayData* d = qs->d;
    if (d->size <= 0 || d->size > 1024 * 1024) return {};
    const auto* chars = reinterpret_cast<const uint16_t*>(reinterpret_cast<const uint8_t*>(d) + d->offset);
    return utf16ToUtf8(chars, d->size);
}

QStringRaw makeQString(const std::string& utf8) {
    QStringRaw qs{nullptr};
    if (g_qt.qstring_fromUtf8) {
        g_qt.qstring_fromUtf8(&qs, utf8.c_str(), static_cast<int>(utf8.size()));
    }
    return qs;
}

void destroyQString(QStringRaw& qs) {
    if (qs.d && g_qt.qstring_dtor) {
        g_qt.qstring_dtor(&qs);
        qs.d = nullptr;
    }
}

void disposeQList(QListDataRaw& list) {
    if (!list.d) return;
    // RefCount: -1 means static shared_null; >0 means refcounted heap data
    if (list.d->ref > 0) {
        if (InterlockedDecrement(reinterpret_cast<volatile LONG*>(&list.d->ref)) == 0) {
            if (g_qt.qlist_dispose) g_qt.qlist_dispose(list.d);
        }
    }
    list.d = nullptr;
}

uint64_t getFileMtime(const std::wstring& path) {
    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad)) return 0;
    return (static_cast<uint64_t>(fad.ftLastWriteTime.dwHighDateTime) << 32) | fad.ftLastWriteTime.dwLowDateTime;
}

bool readFileUtf8(const std::wstring& path, std::string& out) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER sz{};
    if (!GetFileSizeEx(h, &sz) || sz.QuadPart <= 0 || sz.QuadPart > 16 * 1024 * 1024) {
        CloseHandle(h);
        return false;
    }
    out.resize(static_cast<size_t>(sz.QuadPart));
    DWORD readBytes = 0;
    BOOL ok = ReadFile(h, &out[0], static_cast<DWORD>(sz.QuadPart), &readBytes, nullptr);
    CloseHandle(h);
    if (!ok) return false;
    out.resize(readBytes);
    // Strip UTF-8 BOM if present
    if (out.size() >= 3 && static_cast<uint8_t>(out[0]) == 0xEF &&
        static_cast<uint8_t>(out[1]) == 0xBB && static_cast<uint8_t>(out[2]) == 0xBF) {
        out.erase(0, 3);
    }
    return true;
}

void appendLineUtf8(const std::wstring& path, const std::string& line) {
    AcquireSRWLockExclusive(&g_logLock);
    HANDLE h = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        std::string msg = line + "\r\n";
        WriteFile(h, msg.data(), static_cast<DWORD>(msg.size()), &written, nullptr);
        CloseHandle(h);
    }
    ReleaseSRWLockExclusive(&g_logLock);
}

void logInfo(const std::string& msg) {
    if (g_baseDir.empty()) return;
    SYSTEMTIME st{};
    GetLocalTime(&st);
    char buf[64];
    std::snprintf(buf, sizeof(buf), "[%04d-%02d-%02d %02d:%02d:%02d.%03d] ",
                  st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    appendLineUtf8(g_baseDir + L"\\jumpdesktop_zh.log", std::string(buf) + msg);
}

// ============================================================================
// Minimal Self-Contained UTF-8 JSON Parser
// ============================================================================

struct JsonValue {
    enum Type { Null, Bool, Number, String, Array, Object } type = Null;
    bool bval = false;
    double nval = 0;
    std::string sval;
    std::vector<JsonValue> arr;
    std::vector<std::pair<std::string, JsonValue>> obj;

    const JsonValue* get(const char* key) const {
        if (type != Object) return nullptr;
        for (const auto& kv : obj) {
            if (kv.first == key) return &kv.second;
        }
        return nullptr;
    }
};

class JsonParser {
public:
    explicit JsonParser(const std::string& s) : s_(s), pos_(0) {}

    bool parse(JsonValue& out) {
        skipWs();
        if (!parseValue(out)) return false;
        skipWs();
        return pos_ == s_.size();
    }

private:
    const std::string& s_;
    size_t pos_;

    void skipWs() {
        while (pos_ < s_.size()) {
            char c = s_[pos_];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                ++pos_;
            } else {
                break;
            }
        }
    }

    static void appendUtf8CodePoint(std::string& out, uint32_t cp) {
        if (cp <= 0x7F) {
            out.push_back(static_cast<char>(cp));
        } else if (cp <= 0x7FF) {
            out.push_back(static_cast<char>(0xC0 | ((cp >> 6) & 0x1F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp <= 0xFFFF) {
            out.push_back(static_cast<char>(0xE0 | ((cp >> 12) & 0x0F)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp <= 0x10FFFF) {
            out.push_back(static_cast<char>(0xF0 | ((cp >> 18) & 0x07)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }

    bool parseHex4(uint16_t& val) {
        if (pos_ + 4 > s_.size()) return false;
        val = 0;
        for (int i = 0; i < 4; ++i) {
            char c = s_[pos_++];
            val <<= 4;
            if (c >= '0' && c <= '9') val |= (c - '0');
            else if (c >= 'a' && c <= 'f') val |= (c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') val |= (c - 'A' + 10);
            else return false;
        }
        return true;
    }

    bool parseString(std::string& out) {
        if (pos_ >= s_.size() || s_[pos_] != '"') return false;
        ++pos_;
        out.clear();
        while (pos_ < s_.size()) {
            char c = s_[pos_++];
            if (c == '"') return true;
            if (c == '\\') {
                if (pos_ >= s_.size()) return false;
                char e = s_[pos_++];
                switch (e) {
                    case '"': out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/': out.push_back('/'); break;
                    case 'b': out.push_back('\b'); break;
                    case 'f': out.push_back('\f'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    case 'u': {
                        uint16_t u1 = 0;
                        if (!parseHex4(u1)) return false;
                        uint32_t cp = u1;
                        if (u1 >= 0xD800 && u1 <= 0xDBFF) {
                            if (pos_ + 2 <= s_.size() && s_[pos_] == '\\' && s_[pos_ + 1] == 'u') {
                                pos_ += 2;
                                uint16_t u2 = 0;
                                if (!parseHex4(u2)) return false;
                                if (u2 >= 0xDC00 && u2 <= 0xDFFF) {
                                    cp = 0x10000 + ((static_cast<uint32_t>(u1 - 0xD800) << 10) | (u2 - 0xDC00));
                                }
                            }
                        }
                        appendUtf8CodePoint(out, cp);
                        break;
                    }
                    default:
                        return false;
                }
            } else {
                out.push_back(c);
            }
        }
        return false;
    }

    bool parseValue(JsonValue& out) {
        skipWs();
        if (pos_ >= s_.size()) return false;
        char c = s_[pos_];
        if (c == '"') {
            out.type = JsonValue::String;
            return parseString(out.sval);
        }
        if (c == '{') {
            out.type = JsonValue::Object;
            ++pos_;
            skipWs();
            if (pos_ < s_.size() && s_[pos_] == '}') { ++pos_; return true; }
            while (pos_ < s_.size()) {
                skipWs();
                std::string key;
                if (!parseString(key)) return false;
                skipWs();
                if (pos_ >= s_.size() || s_[pos_] != ':') return false;
                ++pos_;
                JsonValue val;
                if (!parseValue(val)) return false;
                out.obj.emplace_back(std::move(key), std::move(val));
                skipWs();
                if (pos_ >= s_.size()) return false;
                if (s_[pos_] == '}') { ++pos_; return true; }
                if (s_[pos_] != ',') return false;
                ++pos_;
            }
            return false;
        }
        if (c == '[') {
            out.type = JsonValue::Array;
            ++pos_;
            skipWs();
            if (pos_ < s_.size() && s_[pos_] == ']') { ++pos_; return true; }
            while (pos_ < s_.size()) {
                JsonValue elem;
                if (!parseValue(elem)) return false;
                out.arr.emplace_back(std::move(elem));
                skipWs();
                if (pos_ >= s_.size()) return false;
                if (s_[pos_] == ']') { ++pos_; return true; }
                if (s_[pos_] != ',') return false;
                ++pos_;
            }
            return false;
        }
        if (s_.compare(pos_, 4, "true") == 0) {
            out.type = JsonValue::Bool; out.bval = true; pos_ += 4; return true;
        }
        if (s_.compare(pos_, 5, "false") == 0) {
            out.type = JsonValue::Bool; out.bval = false; pos_ += 5; return true;
        }
        if (s_.compare(pos_, 4, "null") == 0) {
            out.type = JsonValue::Null; pos_ += 4; return true;
        }
        if (c == '-' || (c >= '0' && c <= '9')) {
            out.type = JsonValue::Number;
            size_t start = pos_;
            if (s_[pos_] == '-') ++pos_;
            while (pos_ < s_.size() && ((s_[pos_] >= '0' && s_[pos_] <= '9') || s_[pos_] == '.' || s_[pos_] == 'e' || s_[pos_] == 'E' || s_[pos_] == '+' || s_[pos_] == '-')) {
                ++pos_;
            }
            out.nval = std::strtod(s_.substr(start, pos_ - start).c_str(), nullptr);
            return true;
        }
        return false;
    }
};

// ============================================================================
// Pattern Rule Compiler & Matcher
// ============================================================================

bool compilePatternRule(const std::string& srcTpl, const std::string& dstTpl, PatternRule& out) {
    out.srcParts.clear();
    out.srcSlots.clear();
    out.dstTemplate = dstTpl;

    size_t cur = 0;
    while (cur <= srcTpl.size()) {
        size_t open = srcTpl.find('{', cur);
        if (open == std::string::npos || open + 2 >= srcTpl.size() || srcTpl[open + 2] != '}' ||
            srcTpl[open + 1] < '1' || srcTpl[open + 1] > '9') {
            out.srcParts.push_back(srcTpl.substr(cur));
            break;
        }
        out.srcParts.push_back(srcTpl.substr(cur, open - cur));
        out.srcSlots.push_back(srcTpl[open + 1] - '0');
        cur = open + 3;
    }
    return !out.srcSlots.empty();
}

bool matchPatternRule(const PatternRule& rule, const std::string& input, std::string& output) {
    if (rule.srcParts.empty() || rule.srcSlots.empty()) return false;
    const std::string& first = rule.srcParts[0];
    if (!first.empty()) {
        if (input.size() < first.size() || input.compare(0, first.size(), first) != 0) return false;
    }
    const std::string& last = rule.srcParts.back();
    if (!last.empty()) {
        if (input.size() < last.size() || input.compare(input.size() - last.size(), last.size(), last) != 0) return false;
    }

    std::string captures[10];
    size_t pos = first.size();
    size_t numSlots = rule.srcSlots.size();

    for (size_t i = 0; i < numSlots; ++i) {
        const std::string& nextLit = rule.srcParts[i + 1];
        size_t endPos = std::string::npos;
        if (i + 1 == numSlots) {
            if (input.size() < last.size() || pos > input.size() - last.size()) return false;
            endPos = input.size() - last.size();
        } else {
            if (nextLit.empty()) return false;
            endPos = input.find(nextLit, pos);
            if (endPos == std::string::npos) return false;
        }
        if (endPos == pos) return false; // non-empty capture required
        int slot = rule.srcSlots[i];
        if (slot >= 1 && slot <= 9) {
            captures[slot] = input.substr(pos, endPos - pos);
        }
        pos = endPos + nextLit.size();
    }
    if (pos != input.size()) return false;

    output.clear();
    const std::string& dst = rule.dstTemplate;
    for (size_t i = 0; i < dst.size(); ) {
        if (dst[i] == '{' && i + 2 < dst.size() && dst[i + 2] == '}' && dst[i + 1] >= '1' && dst[i + 1] <= '9') {
            output += captures[dst[i + 1] - '0'];
            i += 3;
        } else {
            output.push_back(dst[i++]);
        }
    }
    return true;
}

// ============================================================================
// Dictionary & Config Loading
// ============================================================================

void loadConfigLocked(bool force) {
    std::wstring cfgPath = g_baseDir + L"\\config.json";
    uint64_t mtime = getFileMtime(cfgPath);
    if (!force && mtime == g_dict.cfgMtime) return;
    g_dict.cfgMtime = mtime;

    std::string raw;
    if (!readFileUtf8(cfgPath, raw)) return;
    JsonValue root;
    JsonParser parser(raw);
    if (!parser.parse(root) || root.type != JsonValue::Object) return;

    if (const auto* v = root.get("enabled"); v && v->type == JsonValue::Bool) {
        g_enabled.store(v->bval);
    }
    if (const auto* v = root.get("logUntranslated"); v && v->type == JsonValue::Bool) {
        g_logUntranslated.store(v->bval);
    }
}

bool loadDictionaryLocked(bool force) {
    std::wstring dictPath = g_baseDir + L"\\i18n_zh.json";
    uint64_t mtime = getFileMtime(dictPath);
    if (!force && mtime == g_dict.dictMtime) return false;

    std::string raw;
    if (!readFileUtf8(dictPath, raw)) return false;

    JsonValue root;
    JsonParser parser(raw);
    if (!parser.parse(root) || root.type != JsonValue::Object) {
        logInfo("ERROR: failed to parse i18n_zh.json");
        return false;
    }

    Dictionary next;
    next.dictMtime = mtime;
    next.cfgMtime = g_dict.cfgMtime;

    if (const auto* ex = root.get("exact"); ex && ex->type == JsonValue::Object) {
        next.exact.reserve(ex->obj.size() * 2);
        for (const auto& kv : ex->obj) {
            if (kv.second.type == JsonValue::String && !kv.second.sval.empty()) {
                next.exact[kv.first] = kv.second.sval;
            }
        }
    }

    if (const auto* ctxs = root.get("contexts"); ctxs && ctxs->type == JsonValue::Object) {
        for (const auto& ckv : ctxs->obj) {
            if (ckv.second.type == JsonValue::Object) {
                auto& cmap = next.contexts[ckv.first];
                for (const auto& kv : ckv.second.obj) {
                    if (kv.second.type == JsonValue::String && !kv.second.sval.empty()) {
                        cmap[kv.first] = kv.second.sval;
                    }
                }
            }
        }
    }

    if (const auto* pats = root.get("patterns"); pats && pats->type == JsonValue::Array) {
        for (const auto& item : pats->arr) {
            if (item.type == JsonValue::Object) {
                const auto* f = item.get("from");
                const auto* t = item.get("to");
                if (f && t && f->type == JsonValue::String && t->type == JsonValue::String) {
                    PatternRule r;
                    if (compilePatternRule(f->sval, t->sval, r)) {
                        next.patterns.push_back(std::move(r));
                    }
                }
            }
        }
    }

    g_dict.exact = std::move(next.exact);
    g_dict.contexts = std::move(next.contexts);
    g_dict.patterns = std::move(next.patterns);
    g_dict.dictMtime = next.dictMtime;

    char buf[192];
    std::snprintf(buf, sizeof(buf), "Loaded i18n_zh.json: exact=%zu contexts=%zu patterns=%zu enabled=%d",
                  g_dict.exact.size(), g_dict.contexts.size(), g_dict.patterns.size(), g_enabled.load() ? 1 : 0);
    logInfo(buf);
    return true;
}

// ============================================================================
// Core Translation Logic
// ============================================================================

bool containsCJK(const std::string& s) {
    for (size_t i = 0; i + 2 < s.size(); ++i) {
        uint8_t b0 = static_cast<uint8_t>(s[i]);
        uint8_t b1 = static_cast<uint8_t>(s[i + 1]);
        uint8_t b2 = static_cast<uint8_t>(s[i + 2]);
        // UTF-8 CJK Unified Ideographs: U+4E00..U+9FFF => E4 B8 80 .. E9 BF BF
        if (b0 >= 0xE4 && b0 <= 0xE9 && (b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80) {
            return true;
        }
    }
    return false;
}

bool hasAsciiLetter(const std::string& s) {
    for (char c : s) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) return true;
    }
    return false;
}

bool shouldSkipString(const std::string& s) {
    if (s.size() < 2 || s.size() > 2048) return true;
    if (containsCJK(s)) return true;
    if (!hasAsciiLetter(s)) return true;
    if (s.rfind("http://", 0) == 0 || s.rfind("https://", 0) == 0 || s.rfind("jump://", 0) == 0) return true;
    if (s.size() >= 3 && s[1] == ':' && (s[2] == '\\' || s[2] == '/')) return true;
    if (s.rfind(":/", 0) == 0) return true;
    // Skip Qt keyboard shortcuts like Ctrl+Q, Ctrl+Alt+F11
    if (s.rfind("Ctrl+", 0) == 0 || s.rfind("Alt+", 0) == 0 || s.rfind("Shift+", 0) == 0) return true;
    return false;
}

void maybeLogUntranslated(const std::string& src, const char* tag) {
    if (!g_logUntranslated.load()) return;
    if (src.size() > 300) return;
    AcquireSRWLockExclusive(&g_logLock);
    std::string key = std::string(tag ? tag : "") + "|" + src;
    bool isNew = g_loggedUntranslated.insert(key).second;
    ReleaseSRWLockExclusive(&g_logLock);
    if (isNew) {
        std::string esc = src;
        for (size_t p = 0; (p = esc.find('\n', p)) != std::string::npos; p += 2) esc.replace(p, 1, "\\n");
        appendLineUtf8(g_baseDir + L"\\untranslated.log", "[" + std::string(tag ? tag : "ui") + "] " + esc);
    }
}

bool lookupTranslation(const std::string& src, const char* ctx, const char* tag, std::string& out) {
    if (!g_enabled.load()) return false;
    if (shouldSkipString(src)) return false;

    AcquireSRWLockShared(&g_dictLock);

    // 1. Context-specific exact match
    if (ctx && ctx[0]) {
        auto cit = g_dict.contexts.find(ctx);
        if (cit != g_dict.contexts.end()) {
            auto it = cit->second.find(src);
            if (it != cit->second.end()) {
                out = it->second;
                ReleaseSRWLockShared(&g_dictLock);
                return true;
            }
        }
    }

    // 2. Global exact match
    auto it = g_dict.exact.find(src);
    if (it != g_dict.exact.end()) {
        out = it->second;
        ReleaseSRWLockShared(&g_dictLock);
        return true;
    }

    // 3. Handle tab-separated shortcut suffix (e.g. "&Copy\tCtrl+C")
    size_t tabPos = src.find('\t');
    if (tabPos != std::string::npos && tabPos > 0) {
        std::string head = src.substr(0, tabPos);
        std::string tail = src.substr(tabPos);
        auto hit = g_dict.exact.find(head);
        if (hit != g_dict.exact.end()) {
            out = hit->second + tail;
            ReleaseSRWLockShared(&g_dictLock);
            return true;
        }
    }

    // 4. Strip single mnemonic '&' (not '&&') and retry exact lookup
    if (src.find('&') != std::string::npos && src.find("&&") == std::string::npos && src.find('<') == std::string::npos) {
        std::string stripped;
        stripped.reserve(src.size());
        for (char c : src) {
            if (c != '&') stripped.push_back(c);
        }
        auto sit = g_dict.exact.find(stripped);
        if (sit != g_dict.exact.end()) {
            out = sit->second;
            ReleaseSRWLockShared(&g_dictLock);
            return true;
        }
    }

    // 5. Pattern rules
    for (const auto& rule : g_dict.patterns) {
        if (matchPatternRule(rule, src, out)) {
            ReleaseSRWLockShared(&g_dictLock);
            return true;
        }
    }

    ReleaseSRWLockShared(&g_dictLock);
    maybeLogUntranslated(src, tag);
    return false;
}

void replacePercentN(std::string& s, int n) {
    if (n < 0) return;
    std::string num = std::to_string(n);
    for (size_t p = 0; (p = s.find("%n", p)) != std::string::npos; p += num.size()) {
        s.replace(p, 2, num);
    }
}

struct ScopedHookGuard {
    bool prev;
    ScopedHookGuard() : prev(g_inHook) { g_inHook = true; }
    ~ScopedHookGuard() { g_inHook = prev; }
};

// ============================================================================
// Hook Implementations
// ============================================================================

QStringRaw* hk_QCoreApp_translate(QStringRaw* outRet, const char* ctx, const char* src, const char* disamb, int n) {
    if (!g_inHook && src && src[0]) {
        ScopedHookGuard guard;
        std::string tr;
        std::string key(src);
        if (lookupTranslation(key, ctx, ctx ? ctx : "translate", tr)) {
            replacePercentN(tr, n);
            if (g_qt.qstring_fromUtf8) {
                return g_qt.qstring_fromUtf8(outRet, tr.c_str(), static_cast<int>(tr.size()));
            }
        }
    }
    return g_orig_QCoreApp_translate(outRet, ctx, src, disamb, n);
}

QStringRaw* hk_QMetaObject_tr(const void* self, QStringRaw* outRet, const char* src, const char* disamb, int n) {
    if (!g_inHook && src && src[0]) {
        ScopedHookGuard guard;
        const char* ctx = (self && g_qt.qmeta_className) ? g_qt.qmeta_className(self) : nullptr;
        std::string tr;
        if (lookupTranslation(std::string(src), ctx, ctx ? ctx : "QMetaObject::tr", tr)) {
            replacePercentN(tr, n);
            if (g_qt.qstring_fromUtf8) {
                return g_qt.qstring_fromUtf8(outRet, tr.c_str(), static_cast<int>(tr.size()));
            }
        }
    }
    return g_orig_QMetaObject_tr(self, outRet, src, disamb, n);
}

QStringRaw* hk_QObject_tr(QStringRaw* outRet, const char* src, const char* disamb, int n) {
    if (!g_inHook && src && src[0]) {
        ScopedHookGuard guard;
        std::string tr;
        if (lookupTranslation(std::string(src), "QObject", "QObject::tr", tr)) {
            replacePercentN(tr, n);
            if (g_qt.qstring_fromUtf8) {
                return g_qt.qstring_fromUtf8(outRet, tr.c_str(), static_cast<int>(tr.size()));
            }
        }
    }
    return g_orig_QObject_tr(outRet, src, disamb, n);
}

// Generic helper for void(this, const QString&)
template <FnVoidSelfQStr* OrigFn, const char* Tag>
void hk_VoidSelfQStr(void* self, const QStringRaw* text) {
    if (!g_inHook && text) {
        ScopedHookGuard guard;
        std::string s = qstringToUtf8(text);
        std::string tr;
        if (lookupTranslation(s, nullptr, Tag, tr)) {
            QStringRaw qtr = makeQString(tr);
            (*OrigFn)(self, &qtr);
            destroyQString(qtr);
            return;
        }
    }
    (*OrigFn)(self, text);
}

template <FnPtrSelfQStr* OrigFn, const char* Tag>
void* hk_PtrSelfQStr(void* self, const QStringRaw* text) {
    if (!g_inHook && text) {
        ScopedHookGuard guard;
        std::string s = qstringToUtf8(text);
        std::string tr;
        if (lookupTranslation(s, nullptr, Tag, tr)) {
            QStringRaw qtr = makeQString(tr);
            void* ret = (*OrigFn)(self, &qtr);
            destroyQString(qtr);
            return ret;
        }
    }
    return (*OrigFn)(self, text);
}

template <FnVoidSelfIntQStr* OrigFn, const char* Tag>
void hk_VoidSelfIntQStr(void* self, int idx, const QStringRaw* text) {
    if (!g_inHook && text) {
        ScopedHookGuard guard;
        std::string s = qstringToUtf8(text);
        std::string tr;
        if (lookupTranslation(s, nullptr, Tag, tr)) {
            QStringRaw qtr = makeQString(tr);
            (*OrigFn)(self, idx, &qtr);
            destroyQString(qtr);
            return;
        }
    }
    (*OrigFn)(self, idx, text);
}

static constexpr char TAG_QLABEL[] = "QLabel";
static constexpr char TAG_QBTN[] = "QAbstractButton";
static constexpr char TAG_QACT[] = "QAction";
static constexpr char TAG_QACT_TIP[] = "QAction::toolTip";
static constexpr char TAG_QMENU[] = "QMenu";
static constexpr char TAG_QWID_TITLE[] = "QWidget::title";
static constexpr char TAG_QWID_TIP[] = "QWidget::toolTip";
static constexpr char TAG_QGRP[] = "QGroupBox";
static constexpr char TAG_QTAB[] = "QTabWidget";
static constexpr char TAG_QLINE[] = "QLineEdit::placeholder";
static constexpr char TAG_QCOMBO[] = "QComboBox";
static constexpr char TAG_QLISTI[] = "QListWidgetItem";
static constexpr char TAG_QTBLI[] = "QTableWidgetItem";
static constexpr char TAG_QSPIN[] = "QSpinBox::suffix";
static constexpr char TAG_QMSG_TITLE[] = "QMessageBox::title";
static constexpr char TAG_QMSG_TEXT[] = "QMessageBox::text";
static constexpr char TAG_QMSG_INFO[] = "QMessageBox::info";
static constexpr char TAG_QSTDITEM[] = "QStandardItem";
static constexpr char TAG_QTEXTDOC[] = "QTextDocument";

void* hk_QLabel_ctor(void* self, const QStringRaw* text, void* parent, int flags) {
    if (!g_inHook && text) {
        ScopedHookGuard guard;
        std::string tr;
        if (lookupTranslation(qstringToUtf8(text), nullptr, "QLabel::ctor", tr)) {
            QStringRaw qtr = makeQString(tr);
            void* ret = g_orig_QLabel_ctor(self, &qtr, parent, flags);
            destroyQString(qtr);
            return ret;
        }
    }
    return g_orig_QLabel_ctor(self, text, parent, flags);
}

void* hk_QCheckBox_ctor(void* self, const QStringRaw* text, void* parent) {
    if (!g_inHook && text) {
        ScopedHookGuard guard;
        std::string tr;
        if (lookupTranslation(qstringToUtf8(text), nullptr, "QCheckBox::ctor", tr)) {
            QStringRaw qtr = makeQString(tr);
            void* ret = g_orig_QCheckBox_ctor(self, &qtr, parent);
            destroyQString(qtr);
            return ret;
        }
    }
    return g_orig_QCheckBox_ctor(self, text, parent);
}

int hk_QTabWidget_addTab(void* self, void* page, const QStringRaw* label) {
    if (!g_inHook && label) {
        ScopedHookGuard guard;
        std::string tr;
        if (lookupTranslation(qstringToUtf8(label), nullptr, "QTabWidget::addTab", tr)) {
            QStringRaw qtr = makeQString(tr);
            int ret = g_orig_QTabWidget_addTab(self, page, &qtr);
            destroyQString(qtr);
            return ret;
        }
    }
    return g_orig_QTabWidget_addTab(self, page, label);
}

void hk_QComboBox_addItem(void* self, const QStringRaw* text, const void* userData) {
    if (!g_inHook && text) {
        ScopedHookGuard guard;
        std::string tr;
        if (lookupTranslation(qstringToUtf8(text), nullptr, "QComboBox::addItem", tr)) {
            QStringRaw qtr = makeQString(tr);
            g_orig_QComboBox_addItem(self, &qtr, userData);
            destroyQString(qtr);
            return;
        }
    }
    g_orig_QComboBox_addItem(self, text, userData);
}

void* hk_QMessageBox_addButton(void* self, const QStringRaw* text, int role) {
    if (!g_inHook && text) {
        ScopedHookGuard guard;
        std::string tr;
        if (lookupTranslation(qstringToUtf8(text), nullptr, "QMessageBox::addButton", tr)) {
            QStringRaw qtr = makeQString(tr);
            void* ret = g_orig_QMessageBox_addButton(self, &qtr, role);
            destroyQString(qtr);
            return ret;
        }
    }
    return g_orig_QMessageBox_addButton(self, text, role);
}

template <FnQMsgBoxStatic* OrigFn, const char* Tag>
int hk_QMessageBox_static(void* parent, const QStringRaw* title, const QStringRaw* text, int buttons, int defaultBtn) {
    if (!g_inHook) {
        ScopedHookGuard guard;
        std::string t1, t2;
        bool has1 = title && lookupTranslation(qstringToUtf8(title), nullptr, Tag, t1);
        bool has2 = text && lookupTranslation(qstringToUtf8(text), nullptr, Tag, t2);
        if (has1 || has2) {
            QStringRaw qt1{nullptr}, qt2{nullptr};
            if (has1) qt1 = makeQString(t1);
            if (has2) qt2 = makeQString(t2);
            int ret = (*OrigFn)(parent, has1 ? &qt1 : title, has2 ? &qt2 : text, buttons, defaultBtn);
            if (has1) destroyQString(qt1);
            if (has2) destroyQString(qt2);
            return ret;
        }
    }
    return (*OrigFn)(parent, title, text, buttons, defaultBtn);
}

static constexpr char TAG_QMSG_Q[] = "QMessageBox::question";
static constexpr char TAG_QMSG_W[] = "QMessageBox::warning";
static constexpr char TAG_QMSG_C[] = "QMessageBox::critical";

QStringRaw* hk_QInputDialog_getText(QStringRaw* outRet, void* parent, const QStringRaw* title, const QStringRaw* label,
                                    int echoMode, const QStringRaw* text, bool* ok, int flags, int inputHints) {
    if (!g_inHook) {
        ScopedHookGuard guard;
        std::string t1, t2;
        bool has1 = title && lookupTranslation(qstringToUtf8(title), nullptr, "QInputDialog::title", t1);
        bool has2 = label && lookupTranslation(qstringToUtf8(label), nullptr, "QInputDialog::label", t2);
        if (has1 || has2) {
            QStringRaw qt1{nullptr}, qt2{nullptr};
            if (has1) qt1 = makeQString(t1);
            if (has2) qt2 = makeQString(t2);
            QStringRaw* ret = g_orig_QInputDialog_getText(outRet, parent, has1 ? &qt1 : title, has2 ? &qt2 : label,
                                                          echoMode, text, ok, flags, inputHints);
            if (has1) destroyQString(qt1);
            if (has2) destroyQString(qt2);
            return ret;
        }
    }
    return g_orig_QInputDialog_getText(outRet, parent, title, label, echoMode, text, ok, flags, inputHints);
}

void* hk_QFileDialog_ctor(void* self, void* parent, const QStringRaw* caption, const QStringRaw* dir, const QStringRaw* filter) {
    if (!g_inHook) {
        ScopedHookGuard guard;
        std::string t1, t2;
        bool has1 = caption && lookupTranslation(qstringToUtf8(caption), nullptr, "QFileDialog::caption", t1);
        bool has2 = filter && lookupTranslation(qstringToUtf8(filter), nullptr, "QFileDialog::filter", t2);
        if (has1 || has2) {
            QStringRaw qt1{nullptr}, qt2{nullptr};
            if (has1) qt1 = makeQString(t1);
            if (has2) qt2 = makeQString(t2);
            void* ret = g_orig_QFileDialog_ctor(self, parent, has1 ? &qt1 : caption, dir, has2 ? &qt2 : filter);
            if (has1) destroyQString(qt1);
            if (has2) destroyQString(qt2);
            return ret;
        }
    }
    return g_orig_QFileDialog_ctor(self, parent, caption, dir, filter);
}

QStringRaw* hk_QFileDialog_getSaveFileName(QStringRaw* outRet, void* parent, const QStringRaw* caption, const QStringRaw* dir,
                                           const QStringRaw* filter, QStringRaw* selectedFilter, int options) {
    if (!g_inHook) {
        ScopedHookGuard guard;
        std::string t1, t2;
        bool has1 = caption && lookupTranslation(qstringToUtf8(caption), nullptr, "QFileDialog::save", t1);
        bool has2 = filter && lookupTranslation(qstringToUtf8(filter), nullptr, "QFileDialog::filter", t2);
        if (has1 || has2) {
            QStringRaw qt1{nullptr}, qt2{nullptr};
            if (has1) qt1 = makeQString(t1);
            if (has2) qt2 = makeQString(t2);
            QStringRaw* ret = g_orig_QFileDialog_getSaveFileName(outRet, parent, has1 ? &qt1 : caption, dir,
                                                                 has2 ? &qt2 : filter, selectedFilter, options);
            if (has1) destroyQString(qt1);
            if (has2) destroyQString(qt2);
            return ret;
        }
    }
    return g_orig_QFileDialog_getSaveFileName(outRet, parent, caption, dir, filter, selectedFilter, options);
}

void* hk_QFileDialog_getOpenFileNames(void* outRet, void* parent, const QStringRaw* caption, const QStringRaw* dir,
                                      const QStringRaw* filter, QStringRaw* selectedFilter, int options) {
    if (!g_inHook) {
        ScopedHookGuard guard;
        std::string t1, t2;
        bool has1 = caption && lookupTranslation(qstringToUtf8(caption), nullptr, "QFileDialog::open", t1);
        bool has2 = filter && lookupTranslation(qstringToUtf8(filter), nullptr, "QFileDialog::filter", t2);
        if (has1 || has2) {
            QStringRaw qt1{nullptr}, qt2{nullptr};
            if (has1) qt1 = makeQString(t1);
            if (has2) qt2 = makeQString(t2);
            void* ret = g_orig_QFileDialog_getOpenFileNames(outRet, parent, has1 ? &qt1 : caption, dir,
                                                            has2 ? &qt2 : filter, selectedFilter, options);
            if (has1) destroyQString(qt1);
            if (has2) destroyQString(qt2);
            return ret;
        }
    }
    return g_orig_QFileDialog_getOpenFileNames(outRet, parent, caption, dir, filter, selectedFilter, options);
}

void hk_QPainter_drawText(void* self, const void* rectF, const QStringRaw* text, const void* option) {
    if (!g_inHook && text) {
        ScopedHookGuard guard;
        // Only translate exact/pattern matches in drawText, never log user computer names
        std::string s = qstringToUtf8(text);
        if (!shouldSkipString(s) && g_enabled.load()) {
            std::string tr;
            bool matched = false;
            AcquireSRWLockShared(&g_dictLock);
            auto it = g_dict.exact.find(s);
            if (it != g_dict.exact.end()) {
                tr = it->second;
                matched = true;
            } else {
                for (const auto& rule : g_dict.patterns) {
                    if (matchPatternRule(rule, s, tr)) {
                        matched = true;
                        break;
                    }
                }
            }
            ReleaseSRWLockShared(&g_dictLock);
            if (matched) {
                QStringRaw qtr = makeQString(tr);
                g_orig_QPainter_drawText(self, rectF, &qtr, option);
                destroyQString(qtr);
                return;
            }
        }
    }
    g_orig_QPainter_drawText(self, rectF, text, option);
}

// ============================================================================
// PE IAT Patcher
// ============================================================================

struct IatHookSpec {
    const char* dllName;
    const char* funcName;
    void* hookFn;
    void** origOut;
};

bool patchModuleIat(HMODULE mod, const IatHookSpec* specs, size_t count, int& patchedCount) {
    if (!mod) return false;
    auto* base = reinterpret_cast<uint8_t*>(mod);
    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return false;

    const auto& impDir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!impDir.VirtualAddress || !impDir.Size) return false;

    auto* desc = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + impDir.VirtualAddress);
    for (; desc->Name; ++desc) {
        const char* modName = reinterpret_cast<const char*>(base + desc->Name);
        auto* oft = reinterpret_cast<IMAGE_THUNK_DATA64*>(base + (desc->OriginalFirstThunk ? desc->OriginalFirstThunk : desc->FirstThunk));
        auto* ft = reinterpret_cast<IMAGE_THUNK_DATA64*>(base + desc->FirstThunk);

        for (; oft->u1.AddressOfData; ++oft, ++ft) {
            if (IMAGE_SNAP_BY_ORDINAL64(oft->u1.Ordinal)) continue;
            auto* ibn = reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base + oft->u1.AddressOfData);
            const char* fnName = reinterpret_cast<const char*>(ibn->Name);

            for (size_t i = 0; i < count; ++i) {
                if (_stricmp(modName, specs[i].dllName) == 0 && std::strcmp(fnName, specs[i].funcName) == 0) {
                    DWORD oldProt = 0;
                    if (VirtualProtect(&ft->u1.Function, sizeof(void*), PAGE_READWRITE, &oldProt)) {
                        void* currentFn = reinterpret_cast<void*>(ft->u1.Function);
                        if (specs[i].origOut && !*specs[i].origOut && currentFn != specs[i].hookFn) {
                            *specs[i].origOut = currentFn;
                        }
                        if (currentFn != specs[i].hookFn) {
                            ft->u1.Function = reinterpret_cast<ULONGLONG>(specs[i].hookFn);
                            ++patchedCount;
                        }
                        VirtualProtect(&ft->u1.Function, sizeof(void*), oldProt, &oldProt);
                    }
                    break;
                }
            }
        }
    }
    return true;
}

// ============================================================================
// Live Widget-Tree Sweep (runs on Qt GUI thread via WndProc hook)
// ============================================================================

std::string makeKey(const void* ptr, const char* prop, int idx = -1) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%p:%s:%d", ptr, prop, idx);
    return buf;
}

void sweepTextProperty(void* obj, const char* prop, const std::string& curText,
                       FnVoidSelfQStr setter, const char* ctx = nullptr) {
    if (!setter) return;
    std::string k = makeKey(obj, prop);

    if (!g_enabled.load()) {
        // Restore original English text if we cached it
        auto it = g_origTexts.find(k);
        if (it != g_origTexts.end() && it->second != curText) {
            QStringRaw qs = makeQString(it->second);
            setter(obj, &qs);
            destroyQString(qs);
        }
        return;
    }

    // Use cached original English text when hot-reloading dictionary
    std::string source = curText;
    auto it = g_origTexts.find(k);
    if (it != g_origTexts.end()) {
        source = it->second;
    }

    std::string tr;
    if (lookupTranslation(source, ctx, prop, tr) && tr != curText) {
        if (it == g_origTexts.end()) {
            g_origTexts[k] = source;
        }
        QStringRaw qs = makeQString(tr);
        setter(obj, &qs);
        destroyQString(qs);
    }
}

void sweepIndexedProperty(void* obj, const char* prop, int idx, const std::string& curText,
                          FnVoidSelfIntQStr setter) {
    if (!setter) return;
    std::string k = makeKey(obj, prop, idx);

    if (!g_enabled.load()) {
        auto it = g_origTexts.find(k);
        if (it != g_origTexts.end() && it->second != curText) {
            QStringRaw qs = makeQString(it->second);
            setter(obj, idx, &qs);
            destroyQString(qs);
        }
        return;
    }

    std::string source = curText;
    auto it = g_origTexts.find(k);
    if (it != g_origTexts.end()) {
        source = it->second;
    }

    std::string tr;
    if (lookupTranslation(source, nullptr, prop, tr) && tr != curText) {
        if (it == g_origTexts.end()) {
            g_origTexts[k] = source;
        }
        QStringRaw qs = makeQString(tr);
        setter(obj, idx, &qs);
        destroyQString(qs);
    }
}

void sweepActionRecursive(void* action, std::unordered_set<void*>& visitedActions, std::unordered_set<void*>& visitedMenus) {
    if (!action || !visitedActions.insert(action).second) return;

    if (g_qt.qaction_text && g_qt.orig_QAction_setText) {
        QStringRaw qs{nullptr};
        g_qt.qaction_text(action, &qs);
        std::string txt = qstringToUtf8(&qs);
        destroyQString(qs);
        if (!txt.empty()) sweepTextProperty(action, "QAction::text", txt, g_qt.orig_QAction_setText);
    }
    if (g_qt.qaction_toolTip && g_qt.orig_QAction_setToolTip) {
        QStringRaw qs{nullptr};
        g_qt.qaction_toolTip(action, &qs);
        std::string txt = qstringToUtf8(&qs);
        destroyQString(qs);
        if (!txt.empty()) sweepTextProperty(action, "QAction::toolTip", txt, g_qt.orig_QAction_setToolTip);
    }
    if (g_qt.qaction_menu) {
        void* menu = g_qt.qaction_menu(action);
        if (menu && visitedMenus.insert(menu).second) {
            if (g_qt.qmenu_title && g_qt.orig_QMenu_setTitle) {
                QStringRaw qs{nullptr};
                g_qt.qmenu_title(menu, &qs);
                std::string txt = qstringToUtf8(&qs);
                destroyQString(qs);
                if (!txt.empty()) sweepTextProperty(menu, "QMenu::title", txt, g_qt.orig_QMenu_setTitle);
            }
            if (g_qt.qwidget_actions) {
                QListDataRaw acts{nullptr};
                g_qt.qwidget_actions(menu, &acts);
                if (acts.d) {
                    for (int i = acts.d->begin; i < acts.d->end; ++i) {
                        sweepActionRecursive(acts.d->array[i], visitedActions, visitedMenus);
                    }
                    disposeQList(acts);
                }
            }
        }
    }
}

void sweepAllWidgetsOnGuiThread() {
    if (!g_qt.qapp_allWidgets || !g_qt.qobject_inherits) return;
    if (!g_qt.qcoreapp_self || !*g_qt.qcoreapp_self) return;

    ScopedHookGuard guard;
    QListDataRaw widgets{nullptr};
    g_qt.qapp_allWidgets(&widgets);
    if (!widgets.d) return;

    std::unordered_set<void*> visitedActions;
    std::unordered_set<void*> visitedMenus;
    int count = 0;

    for (int i = widgets.d->begin; i < widgets.d->end; ++i) {
        void* w = widgets.d->array[i];
        if (!w) continue;
        ++count;

        // Window title & tooltip
        if (g_qt.qwidget_windowTitle && g_qt.orig_QWidget_setWindowTitle) {
            QStringRaw qs{nullptr};
            g_qt.qwidget_windowTitle(w, &qs);
            std::string txt = qstringToUtf8(&qs);
            destroyQString(qs);
            if (!txt.empty()) sweepTextProperty(w, "QWidget::windowTitle", txt, g_qt.orig_QWidget_setWindowTitle);
        }
        if (g_qt.qwidget_toolTip && g_qt.orig_QWidget_setToolTip) {
            QStringRaw qs{nullptr};
            g_qt.qwidget_toolTip(w, &qs);
            std::string txt = qstringToUtf8(&qs);
            destroyQString(qs);
            if (!txt.empty()) sweepTextProperty(w, "QWidget::toolTip", txt, g_qt.orig_QWidget_setToolTip);
        }

        // Actions (covers QMenuBar, QMenu, QToolBar, context menus)
        if (g_qt.qwidget_actions) {
            QListDataRaw acts{nullptr};
            g_qt.qwidget_actions(w, &acts);
            if (acts.d) {
                for (int j = acts.d->begin; j < acts.d->end; ++j) {
                    sweepActionRecursive(acts.d->array[j], visitedActions, visitedMenus);
                }
                disposeQList(acts);
            }
        }

        // Widget-specific properties
        if (g_qt.qobject_inherits(w, "QLabel") && g_qt.qlabel_text && g_qt.orig_QLabel_setText) {
            QStringRaw qs{nullptr};
            g_qt.qlabel_text(w, &qs);
            std::string txt = qstringToUtf8(&qs);
            destroyQString(qs);
            if (!txt.empty()) sweepTextProperty(w, "QLabel::text", txt, g_qt.orig_QLabel_setText);
        } else if (g_qt.qobject_inherits(w, "QAbstractButton") && g_qt.qbutton_text && g_qt.orig_QAbstractButton_setText) {
            QStringRaw qs{nullptr};
            g_qt.qbutton_text(w, &qs);
            std::string txt = qstringToUtf8(&qs);
            destroyQString(qs);
            if (!txt.empty()) sweepTextProperty(w, "QAbstractButton::text", txt, g_qt.orig_QAbstractButton_setText);
        } else if (g_qt.qobject_inherits(w, "QGroupBox") && g_qt.qgroup_title && g_qt.orig_QGroupBox_setTitle) {
            QStringRaw qs{nullptr};
            g_qt.qgroup_title(w, &qs);
            std::string txt = qstringToUtf8(&qs);
            destroyQString(qs);
            if (!txt.empty()) sweepTextProperty(w, "QGroupBox::title", txt, g_qt.orig_QGroupBox_setTitle);
        } else if (g_qt.qobject_inherits(w, "QMenu") && g_qt.qmenu_title && g_qt.orig_QMenu_setTitle) {
            QStringRaw qs{nullptr};
            g_qt.qmenu_title(w, &qs);
            std::string txt = qstringToUtf8(&qs);
            destroyQString(qs);
            if (!txt.empty()) sweepTextProperty(w, "QMenu::title", txt, g_qt.orig_QMenu_setTitle);
        } else if (g_qt.qobject_inherits(w, "QLineEdit") && g_qt.qlineedit_placeholder && g_qt.orig_QLineEdit_setPlaceholderText) {
            QStringRaw qs{nullptr};
            g_qt.qlineedit_placeholder(w, &qs);
            std::string txt = qstringToUtf8(&qs);
            destroyQString(qs);
            if (!txt.empty()) sweepTextProperty(w, "QLineEdit::placeholder", txt, g_qt.orig_QLineEdit_setPlaceholderText);
        } else if (g_qt.qobject_inherits(w, "QTabWidget") && g_qt.qtab_count && g_qt.qtab_tabText && g_qt.orig_QTabWidget_setTabText) {
            int n = g_qt.qtab_count(w);
            for (int t = 0; t < n; ++t) {
                QStringRaw qs{nullptr};
                g_qt.qtab_tabText(w, &qs, t);
                std::string txt = qstringToUtf8(&qs);
                destroyQString(qs);
                if (!txt.empty()) sweepIndexedProperty(w, "QTabWidget::tab", t, txt, g_qt.orig_QTabWidget_setTabText);
            }
        } else if (g_qt.qobject_inherits(w, "QComboBox") && g_qt.qcombo_count && g_qt.qcombo_itemText && g_qt.orig_QComboBox_setItemText) {
            int n = g_qt.qcombo_count(w);
            for (int t = 0; t < n; ++t) {
                QStringRaw qs{nullptr};
                g_qt.qcombo_itemText(w, &qs, t);
                std::string txt = qstringToUtf8(&qs);
                destroyQString(qs);
                if (!txt.empty()) sweepIndexedProperty(w, "QComboBox::item", t, txt, g_qt.orig_QComboBox_setItemText);
            }
        } else if (g_qt.qobject_inherits(w, "QListWidget") && g_qt.qlistw_count && g_qt.qlistw_item && g_qt.qlistwi_text && g_qt.orig_QListWidgetItem_setText) {
            int n = g_qt.qlistw_count(w);
            for (int t = 0; t < n; ++t) {
                void* item = g_qt.qlistw_item(w, t);
                if (!item) continue;
                QStringRaw qs{nullptr};
                g_qt.qlistwi_text(item, &qs);
                std::string txt = qstringToUtf8(&qs);
                destroyQString(qs);
                if (!txt.empty()) sweepTextProperty(item, "QListWidgetItem::text", txt, g_qt.orig_QListWidgetItem_setText);
            }
        } else if (g_qt.qobject_inherits(w, "QTableWidget") && g_qt.qtablew_colCount && g_qt.qtablew_hHeaderItem && g_qt.qtablewi_text && g_qt.orig_QTableWidgetItem_setText) {
            int cols = g_qt.qtablew_colCount(w);
            for (int c = 0; c < cols; ++c) {
                void* item = g_qt.qtablew_hHeaderItem(w, c);
                if (!item) continue;
                QStringRaw qs{nullptr};
                g_qt.qtablewi_text(item, &qs);
                std::string txt = qstringToUtf8(&qs);
                destroyQString(qs);
                if (!txt.empty()) sweepTextProperty(item, "QTableWidget::header", txt, g_qt.orig_QTableWidgetItem_setText);
            }
        }
    }

    disposeQList(widgets);

    char buf[128];
    std::snprintf(buf, sizeof(buf), "Live UI sweep completed: widgets=%d actions=%zu menus=%zu",
                  count, visitedActions.size(), visitedMenus.size());
    logInfo(buf);
}

// Subclassing trampoline for safe execution on Qt GUI thread
WNDPROC g_prevWndProc = nullptr;
HWND g_hookedHwnd = nullptr;

LRESULT CALLBACK sweepWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    WNDPROC prev = g_prevWndProc;
    if (msg == WM_JUMP_ZH_SWEEP) {
        if (prev && g_hookedHwnd == hwnd) {
            SetWindowLongPtrW(hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(prev));
            g_prevWndProc = nullptr;
            g_hookedHwnd = nullptr;
        }
        sweepAllWidgetsOnGuiThread();
        return 1;
    }
    return prev ? CallWindowProcW(prev, hwnd, msg, wParam, lParam) : DefWindowProcW(hwnd, msg, wParam, lParam);
}

struct FindWndCtx {
    DWORD pid;
    HWND found;
};

BOOL CALLBACK enumWindowsForPid(HWND hwnd, LPARAM lParam) {
    auto* ctx = reinterpret_cast<FindWndCtx*>(lParam);
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid == ctx->pid && IsWindowVisible(hwnd)) {
        wchar_t cls[128]{};
        GetClassNameW(hwnd, cls, 128);
        // Prefer Qt top-level window
        if (wcsstr(cls, L"Qt5QWindow") != nullptr) {
            ctx->found = hwnd;
            return FALSE;
        }
        if (!ctx->found) ctx->found = hwnd;
    }
    return TRUE;
}

bool triggerLiveUiSweep() {
    FindWndCtx ctx{GetCurrentProcessId(), nullptr};
    EnumWindows(enumWindowsForPid, reinterpret_cast<LPARAM>(&ctx));
    if (!ctx.found) return false;

    g_hookedHwnd = ctx.found;
    g_prevWndProc = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(ctx.found, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(sweepWndProc)));
    if (!g_prevWndProc) {
        g_hookedHwnd = nullptr;
        return false;
    }
    DWORD_PTR res = 0;
    SendMessageTimeoutW(ctx.found, WM_JUMP_ZH_SWEEP, 0, 0, SMTO_ABORTIFHUNG | SMTO_NORMAL, 3000, &res);
    // Safety restore if timed out
    if (g_hookedHwnd == ctx.found && g_prevWndProc) {
        SetWindowLongPtrW(ctx.found, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(g_prevWndProc));
        g_prevWndProc = nullptr;
        g_hookedHwnd = nullptr;
    }
    return res == 1;
}

// ============================================================================
// Initialization & Background Hot-Reload Thread
// ============================================================================

template <typename T>
void resolveSym(HMODULE mod, const char* name, T& out) {
    if (mod) {
        auto* raw = reinterpret_cast<void*>(GetProcAddress(mod, name));
        out = reinterpret_cast<T>(raw);
    }
}

bool resolveQtApis() {
    HMODULE hCore = GetModuleHandleW(L"Qt5Core.dll");
    HMODULE hGui = GetModuleHandleW(L"Qt5Gui.dll");
    HMODULE hWid = GetModuleHandleW(L"Qt5Widgets.dll");
    if (!hCore || !hWid) return false;

    resolveSym(hCore, "?fromUtf8@QString@@SA?AV1@PEBDH@Z", g_qt.qstring_fromUtf8);
    resolveSym(hCore, "??1QString@@QEAA@XZ", g_qt.qstring_dtor);
    resolveSym(hCore, "?dispose@QListData@@SAXPEAUData@1@@Z", g_qt.qlist_dispose);
    resolveSym(hCore, "?inherits@QObject@@QEBA_NPEBD@Z", g_qt.qobject_inherits);
    resolveSym(hCore, "?className@QMetaObject@@QEBAPEBDXZ", g_qt.qmeta_className);
    resolveSym(hCore, "?self@QCoreApplication@@0PEAV1@EA", g_qt.qcoreapp_self);

    resolveSym(hWid, "?allWidgets@QApplication@@SA?AV?$QList@PEAVQWidget@@@@XZ", g_qt.qapp_allWidgets);
    resolveSym(hWid, "?actions@QWidget@@QEBA?AV?$QList@PEAVQAction@@@@XZ", g_qt.qwidget_actions);
    resolveSym(hWid, "?windowTitle@QWidget@@QEBA?AVQString@@XZ", g_qt.qwidget_windowTitle);
    resolveSym(hWid, "?toolTip@QWidget@@QEBA?AVQString@@XZ", g_qt.qwidget_toolTip);
    resolveSym(hWid, "?menu@QAction@@QEBAPEAVQMenu@@XZ", g_qt.qaction_menu);
    resolveSym(hWid, "?text@QAction@@QEBA?AVQString@@XZ", g_qt.qaction_text);
    resolveSym(hWid, "?toolTip@QAction@@QEBA?AVQString@@XZ", g_qt.qaction_toolTip);
    resolveSym(hWid, "?title@QMenu@@QEBA?AVQString@@XZ", g_qt.qmenu_title);
    resolveSym(hWid, "?text@QLabel@@QEBA?AVQString@@XZ", g_qt.qlabel_text);
    resolveSym(hWid, "?text@QAbstractButton@@QEBA?AVQString@@XZ", g_qt.qbutton_text);
    resolveSym(hWid, "?title@QGroupBox@@QEBA?AVQString@@XZ", g_qt.qgroup_title);
    resolveSym(hWid, "?placeholderText@QLineEdit@@QEBA?AVQString@@XZ", g_qt.qlineedit_placeholder);
    resolveSym(hWid, "?count@QTabWidget@@QEBAHXZ", g_qt.qtab_count);
    resolveSym(hWid, "?tabText@QTabWidget@@QEBA?AVQString@@H@Z", g_qt.qtab_tabText);
    resolveSym(hWid, "?count@QComboBox@@QEBAHXZ", g_qt.qcombo_count);
    resolveSym(hWid, "?itemText@QComboBox@@QEBA?AVQString@@H@Z", g_qt.qcombo_itemText);
    resolveSym(hWid, "?count@QListWidget@@QEBAHXZ", g_qt.qlistw_count);
    resolveSym(hWid, "?item@QListWidget@@QEBAPEAVQListWidgetItem@@H@Z", g_qt.qlistw_item);
    resolveSym(hWid, "?text@QListWidgetItem@@QEBA?AVQString@@XZ", g_qt.qlistwi_text);
    resolveSym(hWid, "?columnCount@QTableWidget@@QEBAHXZ", g_qt.qtablew_colCount);
    resolveSym(hWid, "?horizontalHeaderItem@QTableWidget@@QEBAPEAVQTableWidgetItem@@H@Z", g_qt.qtablew_hHeaderItem);
    resolveSym(hWid, "?text@QTableWidgetItem@@QEBA?AVQString@@XZ", g_qt.qtablewi_text);

    // Direct unhooked setters from Qt5Widgets.dll export table
    resolveSym(hWid, "?setWindowTitle@QWidget@@QEAAXAEBVQString@@@Z", g_qt.orig_QWidget_setWindowTitle);
    resolveSym(hWid, "?setToolTip@QWidget@@QEAAXAEBVQString@@@Z", g_qt.orig_QWidget_setToolTip);
    resolveSym(hWid, "?setText@QAction@@QEAAXAEBVQString@@@Z", g_qt.orig_QAction_setText);
    resolveSym(hWid, "?setToolTip@QAction@@QEAAXAEBVQString@@@Z", g_qt.orig_QAction_setToolTip);
    resolveSym(hWid, "?setTitle@QMenu@@QEAAXAEBVQString@@@Z", g_qt.orig_QMenu_setTitle);
    resolveSym(hWid, "?setText@QLabel@@QEAAXAEBVQString@@@Z", g_qt.orig_QLabel_setText);
    resolveSym(hWid, "?setText@QAbstractButton@@QEAAXAEBVQString@@@Z", g_qt.orig_QAbstractButton_setText);
    resolveSym(hWid, "?setTitle@QGroupBox@@QEAAXAEBVQString@@@Z", g_qt.orig_QGroupBox_setTitle);
    resolveSym(hWid, "?setPlaceholderText@QLineEdit@@QEAAXAEBVQString@@@Z", g_qt.orig_QLineEdit_setPlaceholderText);
    resolveSym(hWid, "?setTabText@QTabWidget@@QEAAXHAEBVQString@@@Z", g_qt.orig_QTabWidget_setTabText);
    resolveSym(hWid, "?setItemText@QComboBox@@QEAAXHAEBVQString@@@Z", g_qt.orig_QComboBox_setItemText);
    resolveSym(hWid, "?setText@QListWidgetItem@@QEAAXAEBVQString@@@Z", g_qt.orig_QListWidgetItem_setText);
    resolveSym(hWid, "?setText@QTableWidgetItem@@QEAAXAEBVQString@@@Z", g_qt.orig_QTableWidgetItem_setText);

    (void)hGui;
    return g_qt.qstring_fromUtf8 != nullptr && g_qt.qstring_dtor != nullptr;
}

void installAllHooks() {
    HMODULE hExe = GetModuleHandleW(nullptr);
    HMODULE hWid = GetModuleHandleW(L"Qt5Widgets.dll");
    HMODULE hGui = GetModuleHandleW(L"Qt5Gui.dll");

    const IatHookSpec coreSpecs[] = {
        {"Qt5Core.dll", "?translate@QCoreApplication@@SA?AVQString@@PEBD00H@Z", reinterpret_cast<void*>(&hk_QCoreApp_translate), reinterpret_cast<void**>(&g_orig_QCoreApp_translate)},
        {"Qt5Core.dll", "?tr@QMetaObject@@QEBA?AVQString@@PEBD0H@Z", reinterpret_cast<void*>(&hk_QMetaObject_tr), reinterpret_cast<void**>(&g_orig_QMetaObject_tr)},
        {"Qt5Core.dll", "?tr@QObject@@SA?AVQString@@PEBD0H@Z", reinterpret_cast<void*>(&hk_QObject_tr), reinterpret_cast<void**>(&g_orig_QObject_tr)},
    };

    const IatHookSpec exeSpecs[] = {
        {"Qt5Core.dll", "?translate@QCoreApplication@@SA?AVQString@@PEBD00H@Z", reinterpret_cast<void*>(&hk_QCoreApp_translate), reinterpret_cast<void**>(&g_orig_QCoreApp_translate)},
        {"Qt5Core.dll", "?tr@QMetaObject@@QEBA?AVQString@@PEBD0H@Z", reinterpret_cast<void*>(&hk_QMetaObject_tr), reinterpret_cast<void**>(&g_orig_QMetaObject_tr)},
        {"Qt5Core.dll", "?tr@QObject@@SA?AVQString@@PEBD0H@Z", reinterpret_cast<void*>(&hk_QObject_tr), reinterpret_cast<void**>(&g_orig_QObject_tr)},

        {"Qt5Widgets.dll", "?setText@QLabel@@QEAAXAEBVQString@@@Z", reinterpret_cast<void*>(&hk_VoidSelfQStr<&g_orig_QLabel_setText, TAG_QLABEL>), reinterpret_cast<void**>(&g_orig_QLabel_setText)},
        {"Qt5Widgets.dll", "??0QLabel@@QEAA@AEBVQString@@PEAVQWidget@@V?$QFlags@W4WindowType@Qt@@@@@Z", reinterpret_cast<void*>(&hk_QLabel_ctor), reinterpret_cast<void**>(&g_orig_QLabel_ctor)},
        {"Qt5Widgets.dll", "?setText@QAbstractButton@@QEAAXAEBVQString@@@Z", reinterpret_cast<void*>(&hk_VoidSelfQStr<&g_orig_QAbstractButton_setText, TAG_QBTN>), reinterpret_cast<void**>(&g_orig_QAbstractButton_setText)},
        {"Qt5Widgets.dll", "??0QCheckBox@@QEAA@AEBVQString@@PEAVQWidget@@@Z", reinterpret_cast<void*>(&hk_QCheckBox_ctor), reinterpret_cast<void**>(&g_orig_QCheckBox_ctor)},
        {"Qt5Widgets.dll", "?setText@QAction@@QEAAXAEBVQString@@@Z", reinterpret_cast<void*>(&hk_VoidSelfQStr<&g_orig_QAction_setText, TAG_QACT>), reinterpret_cast<void**>(&g_orig_QAction_setText)},
        {"Qt5Widgets.dll", "?setToolTip@QAction@@QEAAXAEBVQString@@@Z", reinterpret_cast<void*>(&hk_VoidSelfQStr<&g_orig_QAction_setToolTip, TAG_QACT_TIP>), reinterpret_cast<void**>(&g_orig_QAction_setToolTip)},
        {"Qt5Widgets.dll", "?setTitle@QMenu@@QEAAXAEBVQString@@@Z", reinterpret_cast<void*>(&hk_VoidSelfQStr<&g_orig_QMenu_setTitle, TAG_QMENU>), reinterpret_cast<void**>(&g_orig_QMenu_setTitle)},
        {"Qt5Widgets.dll", "?addAction@QMenu@@QEAAPEAVQAction@@AEBVQString@@@Z", reinterpret_cast<void*>(&hk_PtrSelfQStr<&g_orig_QMenu_addAction, TAG_QMENU>), reinterpret_cast<void**>(&g_orig_QMenu_addAction)},
        {"Qt5Widgets.dll", "?addMenu@QMenu@@QEAAPEAV1@AEBVQString@@@Z", reinterpret_cast<void*>(&hk_PtrSelfQStr<&g_orig_QMenu_addMenu, TAG_QMENU>), reinterpret_cast<void**>(&g_orig_QMenu_addMenu)},
        {"Qt5Widgets.dll", "?setWindowTitle@QWidget@@QEAAXAEBVQString@@@Z", reinterpret_cast<void*>(&hk_VoidSelfQStr<&g_orig_QWidget_setWindowTitle, TAG_QWID_TITLE>), reinterpret_cast<void**>(&g_orig_QWidget_setWindowTitle)},
        {"Qt5Widgets.dll", "?setToolTip@QWidget@@QEAAXAEBVQString@@@Z", reinterpret_cast<void*>(&hk_VoidSelfQStr<&g_orig_QWidget_setToolTip, TAG_QWID_TIP>), reinterpret_cast<void**>(&g_orig_QWidget_setToolTip)},
        {"Qt5Widgets.dll", "?setTitle@QGroupBox@@QEAAXAEBVQString@@@Z", reinterpret_cast<void*>(&hk_VoidSelfQStr<&g_orig_QGroupBox_setTitle, TAG_QGRP>), reinterpret_cast<void**>(&g_orig_QGroupBox_setTitle)},
        {"Qt5Widgets.dll", "?addTab@QTabWidget@@QEAAHPEAVQWidget@@AEBVQString@@@Z", reinterpret_cast<void*>(&hk_QTabWidget_addTab), reinterpret_cast<void**>(&g_orig_QTabWidget_addTab)},
        {"Qt5Widgets.dll", "?setTabText@QTabWidget@@QEAAXHAEBVQString@@@Z", reinterpret_cast<void*>(&hk_VoidSelfIntQStr<&g_orig_QTabWidget_setTabText, TAG_QTAB>), reinterpret_cast<void**>(&g_orig_QTabWidget_setTabText)},
        {"Qt5Widgets.dll", "?setPlaceholderText@QLineEdit@@QEAAXAEBVQString@@@Z", reinterpret_cast<void*>(&hk_VoidSelfQStr<&g_orig_QLineEdit_setPlaceholderText, TAG_QLINE>), reinterpret_cast<void**>(&g_orig_QLineEdit_setPlaceholderText)},
        {"Qt5Widgets.dll", "?addItem@QComboBox@@QEAAXAEBVQString@@AEBVQVariant@@@Z", reinterpret_cast<void*>(&hk_QComboBox_addItem), reinterpret_cast<void**>(&g_orig_QComboBox_addItem)},
        {"Qt5Widgets.dll", "?setItemText@QComboBox@@QEAAXHAEBVQString@@@Z", reinterpret_cast<void*>(&hk_VoidSelfIntQStr<&g_orig_QComboBox_setItemText, TAG_QCOMBO>), reinterpret_cast<void**>(&g_orig_QComboBox_setItemText)},
        {"Qt5Widgets.dll", "?setText@QListWidgetItem@@QEAAXAEBVQString@@@Z", reinterpret_cast<void*>(&hk_VoidSelfQStr<&g_orig_QListWidgetItem_setText, TAG_QLISTI>), reinterpret_cast<void**>(&g_orig_QListWidgetItem_setText)},
        {"Qt5Widgets.dll", "?setText@QTableWidgetItem@@QEAAXAEBVQString@@@Z", reinterpret_cast<void*>(&hk_VoidSelfQStr<&g_orig_QTableWidgetItem_setText, TAG_QTBLI>), reinterpret_cast<void**>(&g_orig_QTableWidgetItem_setText)},
        {"Qt5Widgets.dll", "?setSuffix@QSpinBox@@QEAAXAEBVQString@@@Z", reinterpret_cast<void*>(&hk_VoidSelfQStr<&g_orig_QSpinBox_setSuffix, TAG_QSPIN>), reinterpret_cast<void**>(&g_orig_QSpinBox_setSuffix)},
        {"Qt5Widgets.dll", "?setWindowTitle@QMessageBox@@QEAAXAEBVQString@@@Z", reinterpret_cast<void*>(&hk_VoidSelfQStr<&g_orig_QMessageBox_setWindowTitle, TAG_QMSG_TITLE>), reinterpret_cast<void**>(&g_orig_QMessageBox_setWindowTitle)},
        {"Qt5Widgets.dll", "?setText@QMessageBox@@QEAAXAEBVQString@@@Z", reinterpret_cast<void*>(&hk_VoidSelfQStr<&g_orig_QMessageBox_setText, TAG_QMSG_TEXT>), reinterpret_cast<void**>(&g_orig_QMessageBox_setText)},
        {"Qt5Widgets.dll", "?setInformativeText@QMessageBox@@QEAAXAEBVQString@@@Z", reinterpret_cast<void*>(&hk_VoidSelfQStr<&g_orig_QMessageBox_setInformativeText, TAG_QMSG_INFO>), reinterpret_cast<void**>(&g_orig_QMessageBox_setInformativeText)},
        {"Qt5Widgets.dll", "?addButton@QMessageBox@@QEAAPEAVQPushButton@@AEBVQString@@W4ButtonRole@1@@Z", reinterpret_cast<void*>(&hk_QMessageBox_addButton), reinterpret_cast<void**>(&g_orig_QMessageBox_addButton)},
        {"Qt5Widgets.dll", "?question@QMessageBox@@SA?AW4StandardButton@1@PEAVQWidget@@AEBVQString@@1V?$QFlags@W4StandardButton@QMessageBox@@@@W421@@Z", reinterpret_cast<void*>(&hk_QMessageBox_static<&g_orig_QMessageBox_question, TAG_QMSG_Q>), reinterpret_cast<void**>(&g_orig_QMessageBox_question)},
        {"Qt5Widgets.dll", "?warning@QMessageBox@@SA?AW4StandardButton@1@PEAVQWidget@@AEBVQString@@1V?$QFlags@W4StandardButton@QMessageBox@@@@W421@@Z", reinterpret_cast<void*>(&hk_QMessageBox_static<&g_orig_QMessageBox_warning, TAG_QMSG_W>), reinterpret_cast<void**>(&g_orig_QMessageBox_warning)},
        {"Qt5Widgets.dll", "?critical@QMessageBox@@SA?AW4StandardButton@1@PEAVQWidget@@AEBVQString@@1V?$QFlags@W4StandardButton@QMessageBox@@@@W421@@Z", reinterpret_cast<void*>(&hk_QMessageBox_static<&g_orig_QMessageBox_critical, TAG_QMSG_C>), reinterpret_cast<void**>(&g_orig_QMessageBox_critical)},
        {"Qt5Widgets.dll", "?getText@QInputDialog@@SA?AVQString@@PEAVQWidget@@AEBV2@1W4EchoMode@QLineEdit@@1PEA_NV?$QFlags@W4WindowType@Qt@@@@V?$QFlags@W4InputMethodHint@Qt@@@@@Z", reinterpret_cast<void*>(&hk_QInputDialog_getText), reinterpret_cast<void**>(&g_orig_QInputDialog_getText)},
        {"Qt5Widgets.dll", "??0QFileDialog@@QEAA@PEAVQWidget@@AEBVQString@@11@Z", reinterpret_cast<void*>(&hk_QFileDialog_ctor), reinterpret_cast<void**>(&g_orig_QFileDialog_ctor)},
        {"Qt5Widgets.dll", "?getSaveFileName@QFileDialog@@SA?AVQString@@PEAVQWidget@@AEBV2@11PEAV2@V?$QFlags@W4Option@QFileDialog@@@@@Z", reinterpret_cast<void*>(&hk_QFileDialog_getSaveFileName), reinterpret_cast<void**>(&g_orig_QFileDialog_getSaveFileName)},
        {"Qt5Widgets.dll", "?getOpenFileNames@QFileDialog@@SA?AVQStringList@@PEAVQWidget@@AEBVQString@@11PEAV4@V?$QFlags@W4Option@QFileDialog@@@@@Z", reinterpret_cast<void*>(&hk_QFileDialog_getOpenFileNames), reinterpret_cast<void**>(&g_orig_QFileDialog_getOpenFileNames)},

        {"Qt5Gui.dll", "??0QStandardItem@@QEAA@AEBVQString@@@Z", reinterpret_cast<void*>(&hk_PtrSelfQStr<&g_orig_QStandardItem_ctor, TAG_QSTDITEM>), reinterpret_cast<void**>(&g_orig_QStandardItem_ctor)},
        {"Qt5Gui.dll", "?drawText@QPainter@@QEAAXAEBVQRectF@@AEBVQString@@AEBVQTextOption@@@Z", reinterpret_cast<void*>(&hk_QPainter_drawText), reinterpret_cast<void**>(&g_orig_QPainter_drawText)},
        {"Qt5Gui.dll", "?setHtml@QTextDocument@@QEAAXAEBVQString@@@Z", reinterpret_cast<void*>(&hk_VoidSelfQStr<&g_orig_QTextDocument_setHtml, TAG_QTEXTDOC>), reinterpret_cast<void**>(&g_orig_QTextDocument_setHtml)},
    };

    int patched = 0;
    patchModuleIat(hExe, exeSpecs, sizeof(exeSpecs) / sizeof(exeSpecs[0]), patched);
    patchModuleIat(hWid, coreSpecs, sizeof(coreSpecs) / sizeof(coreSpecs[0]), patched);
    patchModuleIat(hGui, coreSpecs, sizeof(coreSpecs) / sizeof(coreSpecs[0]), patched);
    g_hooksInstalled.store(patched);

    char buf[128];
    std::snprintf(buf, sizeof(buf), "Installed %d IAT hooks (JumpClient.exe + Qt5Widgets.dll + Qt5Gui.dll)", patched);
    logInfo(buf);
}

DWORD WINAPI monitorThread(LPVOID) {
    // Wait until a visible Qt top-level window exists, then perform initial live UI sweep.
    // This covers both suspended-launch (safety pass) and hot-injection into an already-running app.
    for (int i = 0; i < 50 && !g_shutdown.load(); ++i) {
        Sleep(300);
        if (g_qt.qcoreapp_self && *g_qt.qcoreapp_self) {
            if (triggerLiveUiSweep()) {
                break;
            }
        }
    }

    // Watch i18n_zh.json and config.json for live hot-reload / EN-ZH toggle
    while (!g_shutdown.load()) {
        Sleep(1500);
        if (g_shutdown.load()) break;

        bool prevEnabled = g_enabled.load();
        bool changed = false;

        AcquireSRWLockExclusive(&g_dictLock);
        uint64_t prevCfg = g_dict.cfgMtime;
        loadConfigLocked(false);
        if (g_dict.cfgMtime != prevCfg && g_enabled.load() != prevEnabled) {
            changed = true;
        }
        if (loadDictionaryLocked(false)) {
            changed = true;
        }
        ReleaseSRWLockExclusive(&g_dictLock);

        if (changed) {
            triggerLiveUiSweep();
        }
    }
    return 0;
}

void initBaseDir(HMODULE hMod) {
    wchar_t path[MAX_PATH * 2]{};
    DWORD len = GetModuleFileNameW(hMod, path, MAX_PATH * 2);
    if (len > 0) {
        std::wstring full(path, len);
        size_t sep = full.find_last_of(L"\\/");
        if (sep != std::wstring::npos) {
            g_baseDir = full.substr(0, sep);
        }
    }
}

} // namespace

extern "C" __declspec(dllexport) int JumpDesktopZh_GetHookCount() {
    return g_hooksInstalled.load();
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);
        g_selfModule = hModule;
        initBaseDir(hModule);
        logInfo("=== JumpDesktop CN engine attached ===");

        AcquireSRWLockExclusive(&g_dictLock);
        loadConfigLocked(true);
        loadDictionaryLocked(true);
        ReleaseSRWLockExclusive(&g_dictLock);

        if (resolveQtApis()) {
            installAllHooks();
            HANDLE hThread = CreateThread(nullptr, 0, monitorThread, nullptr, 0, nullptr);
            if (hThread) CloseHandle(hThread);
        } else {
            logInfo("WARNING: Qt5Core.dll / Qt5Widgets.dll not found in process.");
        }
    } else if (reason == DLL_PROCESS_DETACH) {
        g_shutdown.store(true);
    }
    return TRUE;
}
