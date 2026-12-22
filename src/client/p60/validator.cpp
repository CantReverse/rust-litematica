#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincrypt.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <atomic>
#include <cstdarg>
#include <string>

using U = std::uintptr_t;
static SRWLOCK outputMutex = SRWLOCK_INIT;
struct OutputLock {
    explicit OutputLock(SRWLOCK& lock) : lock_(lock) { AcquireSRWLockExclusive(&lock_); }
    ~OutputLock() { ReleaseSRWLockExclusive(&lock_); }
    SRWLOCK& lock_;
};
struct PointerSet {
    U values[4096] = {};
    unsigned used = 0;
    std::size_t count(U value) const {
        for (unsigned i=0; i<used; ++i) if (values[i] == value) return 1;
        return 0;
    }
    bool insert(U value) {
        if (count(value) || used == 4096) return false;
        values[used++] = value;
        return true;
    }
    std::size_t size() const { return used; }
    const U* begin() const { return values; }
    const U* end() const { return values+used; }
};
static std::atomic<bool> unloading{false};
static bool ownsConsole = false;
static HANDLE previousStandardHandles[3] = {};
static constexpr DWORD standardIds[3] = {STD_INPUT_HANDLE,STD_OUTPUT_HANDLE,STD_ERROR_HANDLE};
static HANDLE diagnosticOutput = nullptr;
static HANDLE unloadReceipt = INVALID_HANDLE_VALUE;
namespace diagnostic {
static thread_local bool silent=false;
static void write(const char* text, DWORD length) {
    if (silent) return;
    while (diagnosticOutput && length) {
        DWORD written = 0;
        if (!WriteFile(diagnosticOutput,text,length,&written,nullptr) || !written) break;
        text += written;
        length -= written;
    }
}
static void printf(const char* format, ...) {
    char buffer[8192] = {};
    va_list args;
    va_start(args,format);
    const int length = vsnprintf_s(buffer,sizeof(buffer),_TRUNCATE,format,args);
    va_end(args);
    write(buffer,length < 0 ? static_cast<DWORD>(std::strlen(buffer)) : static_cast<DWORD>(length));
}
static void puts(const char* text) { write(text,static_cast<DWORD>(std::strlen(text))); write("\r\n",2); }
static void putchar(char c) { write(&c,1); }
static void flush() {} // WriteFile is unbuffered here.
}
static constexpr DWORD expectedTimestamp = 0x6ACDECBE;
static constexpr DWORD expectedImageSize = 0x12489000;

// Exact backing-file profile guard; this is not a hash of the mapped process image.
static bool fileHashMatches(const wchar_t* path, const char* expected, const char* label) {
    HANDLE file = CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
    if (file == INVALID_HANDLE_VALUE) { diagnostic::printf("[STOP] cannot read %s for profile hashing\n",label); return false; }
    HCRYPTPROV provider = 0;
    HCRYPTHASH hash = 0;
    bool ok = CryptAcquireContextW(&provider,nullptr,nullptr,PROV_RSA_AES,CRYPT_VERIFYCONTEXT) != FALSE;
    if (ok) ok = CryptCreateHash(provider,CALG_SHA_256,0,0,&hash) != FALSE;
    BYTE buffer[65536] = {};
    DWORD got = 0;
    while (ok) {
        if (!ReadFile(file,buffer,sizeof(buffer),&got,nullptr)) { ok = false; break; }
        if (!got) break;
        ok = CryptHashData(hash,buffer,got,0) != FALSE;
    }
    BYTE digest[32] = {};
    DWORD size = sizeof(digest);
    if (ok) ok = CryptGetHashParam(hash,HP_HASHVAL,digest,&size,0) != FALSE && size == sizeof(digest);
    char hex[65] = {};
    if (ok) {
        static constexpr char digits[] = "0123456789ABCDEF";
        for (unsigned i=0; i<32; ++i) { hex[i*2] = digits[digest[i]>>4]; hex[i*2+1] = digits[digest[i]&15]; }
        ok = std::strcmp(hex,expected) == 0;
    }
    if (hash) CryptDestroyHash(hash);
    if (provider) CryptReleaseContext(provider,0);
    CloseHandle(file);
    diagnostic::printf("[%s] %s backing-file SHA256=%s\n",ok ? "PROFILE MATCH" : "STOP",label,hex[0] ? hex : "unavailable");
    return ok;
}
static bool exactDiskProfile(HMODULE module) {
    wchar_t path[32768] = {};
    const DWORD length = GetModuleFileNameW(module,path,32768);
    if (!length || length >= 32768) return false;
    const std::wstring modulePath(path,length);
    const auto slash = modulePath.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return false;
    const std::wstring metadata = modulePath.substr(0,slash+1) + L"RustClient_Data\\il2cpp_data\\Metadata\\global-metadata.dat";
    if (!fileHashMatches(path,"74A1799430C2FF10F277CC431FCB54D602093AF37B1E3C0B53C93F70F574CDA1","GameAssembly")) return false;
    return fileHashMatches(metadata.c_str(),"90A54633BE8150D0AD64AAED3698793C7A089AC2F11EE53C58C96B56302995DD","metadata");
}

// This DLL already executes inside the process. Avoid a kernel transition for
// every scalar read, retaining access-violation protection and snapshot checks.
static bool copyLocal(U address,void* destination,SIZE_T size) {
    if(!address)return false;
    __try {
        std::atomic_signal_fence(std::memory_order_seq_cst);
        std::memcpy(destination,reinterpret_cast<const void*>(address),size);
        std::atomic_signal_fence(std::memory_order_seq_cst);
        return true;
    }
    __except((GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION||GetExceptionCode()==EXCEPTION_IN_PAGE_ERROR)?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH) {return false;}
}
template<class T> bool read(U address, T& value) {return copyLocal(address,&value,sizeof(value));}
static std::uint32_t rol(std::uint32_t v, unsigned n) { return (v << n) | (v >> (32-n)); }
static std::uint32_t realmDecode(std::uint32_t v) { return rol((v - 0x634EC7E4u) ^ 0x2C2768ADu, 19) - 0xD2CFF71Bu; }
static std::uint32_t listDecode(std::uint32_t v) { return rol(((v - 0x33982715u) ^ 0x178802DFu) + 0xBF060FFEu, 5); }
static std::uint32_t realmEncode(std::uint32_t v) { return (rol(v + 0xD2CFF71Bu, 13) ^ 0x2C2768ADu) + 0x634EC7E4u; }
static std::uint32_t listEncode(std::uint32_t v) { return ((rol(v, 27) - 0xBF060FFEu) ^ 0x178802DFu) + 0x33982715u; }
using Decode = std::uint32_t(*)(std::uint32_t);
static U decode64(std::uint64_t v, Decode decode) {
    return U(decode(std::uint32_t(v))) | (U(decode(std::uint32_t(v >> 32))) << 32);
}

// Mirrors the observed handle-page layout. No calls into game functions.
static bool resolveHandle(U handle, U& target) {
    target = 0;
    if (!handle) return true;
    if (!(handle & 1)) return read(handle, target);
    const U page = handle & ~U(0x1FFF);
    if (handle < page + 40) return false;
    const U index = (handle - page - 40) >> 3;
    std::uint8_t kind = 0;
    std::uint32_t capacity = 0, bits = 0;
    U bitmap = 0, stored = 0;
    if (!read(page + 32, kind) || kind >= 4 || !read(page + 28, capacity) || index >= capacity)
        return false;
    if (!read(page + 16, bitmap) || !read(bitmap + (index >> 5)*4, bits) ||
        !(bits & (1u << (index & 31))) || !read(page + 40 + index*8, stored)) return false;
    target = kind > 1 ? stored : ~stored;
    return true;
}
static bool console() {
    if (diagnosticOutput) return true;
    // A non-null handle can be stale after FreeConsole. Check the handle type
    // rather than assuming its numeric value means output is available.
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    const DWORD type = h && h != INVALID_HANDLE_VALUE ? GetFileType(h) : FILE_TYPE_UNKNOWN;
    char manual[2]{}, hiddenTest[2]{};
    const bool testMode = GetEnvironmentVariableA("RUST_VALIDATOR_MANUAL",manual,sizeof(manual)) != 0;
    const bool consoleTest = GetEnvironmentVariableA("RUST_VALIDATOR_CONSOLE_TEST",hiddenTest,sizeof(hiddenTest)) != 0;
    if (testMode && !consoleTest && (type == FILE_TYPE_PIPE || type == FILE_TYPE_DISK)) {
        return DuplicateHandle(GetCurrentProcess(),h,GetCurrentProcess(),&diagnosticOutput,0,FALSE,DUPLICATE_SAME_ACCESS) != FALSE;
    }
    if (!GetConsoleCP()) {
        for (unsigned i=0; i<3; ++i) {
            HANDLE previous = GetStdHandle(standardIds[i]);
            previousStandardHandles[i] = previous && previous != INVALID_HANDLE_VALUE &&
                GetFileType(previous) != FILE_TYPE_UNKNOWN ? previous : nullptr;
        }
        if (!AllocConsole()) {
            OutputDebugStringA("RustValidatorPlayers: failed to allocate diagnostic console.\n");
            return false;
        }
        ownsConsole = true;
    }
    // Own this handle; never fclose/freopen the host's standard output.
    diagnosticOutput = CreateFileW(L"CONOUT$",GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,
        nullptr,OPEN_EXISTING,0,nullptr);
    if (diagnosticOutput == INVALID_HANDLE_VALUE) {
        diagnosticOutput = nullptr;
        OutputDebugStringA("RustValidatorPlayers: failed to bind console stdout.\n");
        return false;
    }
    SetConsoleTitleW(L"Rust runtime layout validator");
    SetConsoleOutputCP(CP_UTF8);
    if (consoleTest)
        ShowWindow(GetConsoleWindow(),SW_HIDE);
    return true;
}
static bool pointer(U p) { std::uint8_t byte = 0; return p >= 0x10000 && read(p, byte); }
static bool staticFields(U base, U rva, U& klass, U& fields, const char* label) {
    if (!read(base+rva, klass) || !pointer(klass) || !read(klass+0xB8, fields) || !pointer(fields)) {
        diagnostic::printf("[NOT READY] %s TypeInfo/static fields (slot=%p value=%p)\n", label,
            reinterpret_cast<void*>(base+rva), reinterpret_cast<void*>(klass));
        return false;
    }
    diagnostic::printf("[OK] %s class=%p static_fields=%p\n", label,
        reinterpret_cast<void*>(klass), reinterpret_cast<void*>(fields));
    return true;
}
static bool wrapper(U owner, U offset, Decode decode, U& target, const char* label) {
    U object = 0;
    std::uint8_t enabled = 0;
    std::uint64_t encoded = 0;
    if (!read(owner+offset, object) || !pointer(object) || !read(object+0x10, enabled)) {
        diagnostic::printf("[FAIL/TRANSIENT] %s wrapper unreadable at +0x%llX\n", label,
            static_cast<unsigned long long>(offset)); return false;
    }
    if (!enabled) { diagnostic::printf("[NOT READY] %s wrapper flag is zero\n", label); return false; }
    if (!read(object+0x18, encoded)) return false;
    U handle = decode64(encoded, decode);
    if (!resolveHandle(handle, target) || !pointer(target)) {
        diagnostic::printf("[FAIL/TRANSIENT] %s decoded handle=%p target unreadable\n", label,
            reinterpret_cast<void*>(handle)); return false;
    }
    diagnostic::printf("[OK] %s wrapper=%p handle=%p target=%p\n", label,
        reinterpret_cast<void*>(object), reinterpret_cast<void*>(handle), reinterpret_cast<void*>(target));
    return true;
}
static bool isPlayer(U object, U basePlayer) {
    U klass = 0;
    if (!read(object, klass)) return false;
    for (int depth=0; klass && depth<32; ++depth) {
        if (klass == basePlayer) return true;
        if (!read(klass+0x58, klass)) return false;
    }
    return false;
}
static bool readClassName(U object, U& klass, char (&text)[160]) {
    U name = 0;
    text[0] = '\0';
    if (read(object, klass) && read(klass+0x10, name) && name) {
        for (unsigned i=0; i<sizeof(text)-1; ++i) {
            char byte = 0;
            if (!read(name+i, byte)) {
                text[i] = '\0';
                return false;
            }
            if (!byte) { text[i] = '\0'; return true; }
            text[i] = static_cast<unsigned char>(byte) < 32 || byte == 127 ? '?' : byte;
            text[i+1] = '\0';
        }
        return true; // Bounded, possibly truncated class name.
    }
    return false;
}
static void className(U object) {
    U klass = 0;
    char text[160] = {};
    const bool readable = readClassName(object, klass, text);
    if (!readable) diagnostic::printf("[INFO] local class name unavailable or incomplete\n");
    diagnostic::printf("[INFO] local object class=%p name=%s\n", reinterpret_cast<void*>(klass), text);
}
static bool printBuildingCandidate(U object, int index) {
    U klass = 0, afterClass = 0;
    char name[160] = {};
    if (!readClassName(object,klass,name) || std::strcmp(name,"BuildingBlock") != 0) return false;
    std::uint32_t prefab = 0, prefabAgain = 0;
    std::int32_t grade = 0, gradeAgain = 0;
    const bool readable = read(object+0x54,prefab) && read(object+0x358,grade) &&
        read(object+0x54,prefabAgain) && read(object+0x358,gradeAgain) && read(object,afterClass);
    if (!readable) diagnostic::printf("[BUILDING CANDIDATE %d] ptr=%p fields=UNAVAILABLE\n",index,reinterpret_cast<void*>(object));
    else if (prefab != prefabAgain || grade != gradeAgain || klass != afterClass)
        diagnostic::printf("[BUILDING CANDIDATE %d] ptr=%p fields=CHANGED_DURING_READ\n",index,reinterpret_cast<void*>(object));
    else diagnostic::printf("[BUILDING CANDIDATE %d] ptr=%p class=%p candidate_prefab_id=%u candidate_grade=%d (unapproved C1 reads)\n",
        index,reinterpret_cast<void*>(object),reinterpret_cast<void*>(klass),prefab,grade);
    return true;
}

// Candidate display-name field agrees with metadata and native +744 accesses.
// Verify the pointed object is a System.String before interpreting its payload.
static bool readDisplayName(U object, char (&text)[2048], bool& truncated) {
#ifdef RUST_PREVIEW_APP
    (void)object; text[0]=0; truncated=false; return false;
#else

    text[0] = '\0';
    truncated = false;
    U stringObject = 0, klass = 0;
    char classText[160] = {};
    std::int32_t length = 0;
    if (!read(object+0x2E8,stringObject) || !stringObject ||
        !readClassName(stringObject,klass,classText) || std::strcmp(classText,"String") != 0 ||
        !read(stringObject+0x10,length) || length < 0 || length > 4096) return false;
    wchar_t utf16[257] = {};
    int count = length < 256 ? length : 256;
    SIZE_T copied = 0;
    if (count && (!ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(stringObject+0x14),
        utf16,SIZE_T(count)*sizeof(wchar_t),&copied) || copied != SIZE_T(count)*sizeof(wchar_t))) return false;
    truncated = length > count;
    if (truncated && count && utf16[count-1] >= 0xD800 && utf16[count-1] <= 0xDBFF) --count;
    if (!count) return true;
    char utf8[1025] = {};
    const int bytes = WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,utf16,count,utf8,
        static_cast<int>(sizeof(utf8)-1),nullptr,nullptr);
    if (!bytes) return false;
    unsigned output = 0;
    for (int i=0; i<bytes && output<sizeof(text)-2; ++i) {
        const auto c = static_cast<unsigned char>(utf8[i]);
        if (c == '\\' || c == '"') text[output++] = '\\';
        text[output++] = c < 32 || c == 127 ? '?' : static_cast<char>(c);
    }
    text[output] = '\0';
    return true;
#endif
}
static void printDisplayName(U object, const char* label) {
    char text[2048] = {};
    bool truncated = false;
    if (readDisplayName(object,text,truncated))
        diagnostic::printf("%s display_name=\"%s\"%s\n",label,text,truncated ? " [truncated]" : "");
    else diagnostic::printf("%s display_name=<unavailable> (guarded +0x2E8 string check failed)\n",label);
}

struct Collection {
    U list = 0, array = 0;
    std::int32_t count = -1;
    std::uint64_t capacity = 0;
};
static bool readCollection(U dictionary, Collection& collection) {
    return read(dictionary+0x20,collection.list) && pointer(collection.list) &&
        read(collection.list+0x18,collection.count) && read(collection.list+0x10,collection.array) &&
        pointer(collection.array) && read(collection.array+0x18,collection.capacity) &&
        collection.count >= 0 && collection.count <= 1000000 && collection.capacity <= 1000000 &&
        std::uint64_t(collection.count) <= collection.capacity;
}
static bool validatePlayerCollection(U base, U playerType, U local,
    const PointerSet& entityPlayers, bool entityScanAvailable, bool entityScanComplete) {
    diagnostic::puts("\n=== Separate BasePlayer collection (+0x19E0) ===");
    U klass = 0, fields = 0, dictionary = 0;
    Collection collection;
    if (!staticFields(base,0x1111FC58,klass,fields,"BasePlayer static holder") ||
        !wrapper(fields,0x19E0,realmDecode,dictionary,"BasePlayer collection") ||
        !readCollection(dictionary,collection)) {
        diagnostic::puts("[PLAYER LIST INCOMPLETE] holder, wrapper or collection layout was not validated.");
        return false;
    }
    diagnostic::printf("[PLAYER LIST] list=%p array=%p count=%d capacity=%llu\n",
        reinterpret_cast<void*>(collection.list),reinterpret_cast<void*>(collection.array),
        collection.count,static_cast<unsigned long long>(collection.capacity));
    PointerSet players;
    int unreadable = 0, empty = 0, wrongClass = 0, duplicates = 0, readableNames = 0;
    bool foundLocal = false;
    const int scanned = collection.count < 4096 ? collection.count : 4096;
    for (int i=0; i<scanned; ++i) {
        U player = 0;
        if (!read(collection.array+0x20+U(i)*8,player) || (player && !pointer(player))) {
            ++unreadable;
            diagnostic::printf("[PLAYER %d] ptr=%p <unreadable>\n",i,reinterpret_cast<void*>(player));
            continue;
        }
        if (!player) { ++empty; diagnostic::printf("[PLAYER %d] <empty>\n",i); continue; }
        const bool typeMatches = pointer(playerType) && isPlayer(player,playerType);
        if (!typeMatches) ++wrongClass;
        else if (!players.insert(player)) ++duplicates;
        const bool isLocal = local && player == local;
        foundLocal = foundLocal || isLocal;
        U objectClass = 0;
        char name[160] = {}, display[2048] = {};
        bool truncated = false;
        const bool classNamed = readClassName(player,objectClass,name);
        const bool displayNamed = typeMatches && readDisplayName(player,display,truncated);
        readableNames += displayNamed;
        diagnostic::printf("[PLAYER %d] ptr=%p class_name=%s%s%s%s",i,reinterpret_cast<void*>(player),
            name[0] ? name : "<unavailable>",classNamed ? "" : " [name read incomplete]",
            typeMatches ? " [BasePlayer]" : " [CLASS NOT CONFIRMED]",isLocal ? " [LOCAL]" : "");
        if (displayNamed) diagnostic::printf(" display_name=\"%s\"%s",display,truncated ? " [truncated]" : "");
        else diagnostic::printf(" display_name=<unavailable>");
        diagnostic::printf(" entity_list=%s\n",!entityScanAvailable ? "UNAVAILABLE" :
            entityPlayers.count(player) ? "YES" : "NOT SEEN");
    }
    diagnostic::printf("[PLAYER LIST SUMMARY] scanned=%d unique_BasePlayer=%zu readable_names=%d unreadable=%d empty=%d wrong_class=%d duplicates=%d local_in_list=%s\n",
        scanned,players.size(),readableNames,unreadable,empty,wrongClass,duplicates,foundLocal ? "YES" : "NOT SEEN");
    if (entityScanAvailable) {
        std::size_t overlap = 0;
        for (U player : players) overlap += entityPlayers.count(player) != 0;
        diagnostic::printf("[COMPARE] entity_scan_unique_BasePlayer=%zu player_list_unique_BasePlayer=%zu shared=%zu entity_only=%zu player_list_only=%zu\n",
            entityPlayers.size(),players.size(),overlap,entityPlayers.size()-overlap,players.size()-overlap);
        diagnostic::printf("[COMPARE] entity_scan=%s player_list_scan=%s; collections were read sequentially and may differ in membership.\n",
            entityScanComplete ? "complete" : "capped",scanned == collection.count ? "complete" : "capped");
    }
    const bool passed = collection.count > 0 && scanned == collection.count && playerType &&
        !unreadable && !empty && !wrongClass;
    diagnostic::puts(passed ? "[PLAYER LIST PASS] nonempty separate collection contains readable BasePlayer objects." :
        "[PLAYER LIST INCOMPLETE] empty, capped or inconsistent contents; see summary.");
    return passed;
}

extern "C" __declspec(dllexport) int ValidatorSelfTest() {
    unsigned failures = 0;
    std::uint32_t value = 0x67676767;
    for (unsigned i=0; i<10000; ++i) {
        value = value*1664525u + 1013904223u;
        failures += realmDecode(realmEncode(value)) != value;
        failures += listDecode(listEncode(value)) != value;
        const std::uint64_t encoded = (std::uint64_t(realmEncode(~value)) << 32) | realmEncode(value);
        failures += decode64(encoded, realmDecode) != ((U(std::uint32_t(~value)) << 32) | value);
    }
    U slot = 0x123456789ABC, target = 0;
    failures += !resolveHandle(reinterpret_cast<U>(&slot), target) || target != slot;
    // VirtualAlloc bases are 64 KiB aligned, suitable for a synthetic handle page.
    auto p = static_cast<std::uint8_t*>(VirtualAlloc(nullptr, 0x2000, MEM_COMMIT|MEM_RESERVE, PAGE_READWRITE));
    if (!p) return 1;
    std::uint32_t bits = 1;
    *reinterpret_cast<U*>(p+16) = reinterpret_cast<U>(&bits);
    *reinterpret_cast<std::uint32_t*>(p+28) = 1;
    p[32] = 2;
    *reinterpret_cast<U*>(p+40) = slot;
    failures += !resolveHandle(reinterpret_cast<U>(p+41), target) || target != slot;
    p[32] = 1;
    *reinterpret_cast<U*>(p+40) = ~slot;
    failures += !resolveHandle(reinterpret_cast<U>(p+41), target) || target != slot;
    bits = 0;
    failures += resolveHandle(reinterpret_cast<U>(p+41), target);
    VirtualFree(p, 0, MEM_RELEASE);
    // Synthetic managed string: Unicode, quote escaping and malformed lengths.
    alignas(8) unsigned char player[0x300] = {}, klassData[0x20] = {}, stringData[0x40] = {};
    const char stringClassName[] = "String";
    *reinterpret_cast<U*>(klassData+0x10) = reinterpret_cast<U>(stringClassName);
    *reinterpret_cast<U*>(stringData) = reinterpret_cast<U>(klassData);
    *reinterpret_cast<std::int32_t*>(stringData+0x10) = 5;
    const wchar_t sample[] = {L'A', L'"', 0xD83D, 0xDE00, L'\n'};
    std::memcpy(stringData+0x14,sample,sizeof(sample));
    *reinterpret_cast<U*>(player+0x2E8) = reinterpret_cast<U>(stringData);
    char display[2048] = {};
    bool truncated = false;
    failures += !readDisplayName(reinterpret_cast<U>(player),display,truncated) || truncated ||
        std::strcmp(display,"A\\\"\xF0\x9F\x98\x80?") != 0;
    *reinterpret_cast<std::int32_t*>(stringData+0x10) = -1;
    failures += readDisplayName(reinterpret_cast<U>(player),display,truncated);
    *reinterpret_cast<std::int32_t*>(stringData+0x10) = 4097;
    failures += readDisplayName(reinterpret_cast<U>(player),display,truncated);
    *reinterpret_cast<std::int32_t*>(stringData+0x10) = 1;
    *reinterpret_cast<wchar_t*>(stringData+0x14) = 0xD800;
    failures += readDisplayName(reinterpret_cast<U>(player),display,truncated);
    alignas(8) unsigned char longString[0x14+520] = {};
    *reinterpret_cast<U*>(longString) = reinterpret_cast<U>(klassData);
    *reinterpret_cast<std::int32_t*>(longString+0x10) = 257;
    for (unsigned i=0; i<255; ++i) *reinterpret_cast<wchar_t*>(longString+0x14+i*2) = L'X';
    *reinterpret_cast<wchar_t*>(longString+0x14+255*2) = 0xD83D;
    *reinterpret_cast<wchar_t*>(longString+0x14+256*2) = 0xDE00;
    *reinterpret_cast<U*>(player+0x2E8) = reinterpret_cast<U>(longString);
    failures += !readDisplayName(reinterpret_cast<U>(player),display,truncated) || !truncated ||
        std::strlen(display) != 255;
    return failures ? 1 : 0;
}

// Return 0: core snapshot checks passed; 1: not ready/inconsistent; 2: module/build mismatch.
#ifdef RUST_CAPTURE_TEST
#include "capture_test.h"
#endif
#ifdef RUST_CAMERA_DIAGNOSTIC
#include "camera_candidate.h"
#endif
#ifdef RUST_PREVIEW_APP
#include "camera_candidate.h"
#include "preview_app.h"
extern "C" __declspec(dllexport) int PreviewRuntimeSelfTest() { return preview_app::runtimeSelfTest(); }
#endif
extern "C" __declspec(dllexport) int ValidateSnapshot() {
    OutputLock lock(outputMutex);
    if (unloading.load()) return 3;
    if (!console()) return 4;
#ifdef RUST_CAPTURE_TEST
#ifdef RUST_PREVIEW_APP
    return preview_app::run();
#else
#ifdef RUST_CAMERA_DIAGNOSTIC
    return camera_candidate::diagnostic();
#else
    return capture_test::run();
#endif
#endif
#else
    diagnostic::printf("\n=== Rust runtime validation v5 (exact disk profile; building candidates) ===\n");
    if (ValidatorSelfTest()) { diagnostic::puts("[FAIL] internal decoder tests"); return 1; }
    const U base = reinterpret_cast<U>(GetModuleHandleW(L"GameAssembly.dll"));
    if (!base) { diagnostic::puts("[NOT READY] GameAssembly.dll is not loaded in this process."); diagnostic::flush(); return 2; }
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS64 nt{};
    if (!read(base,dos) || dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew < 0 ||
        dos.e_lfanew > 0x100000 || !read(base+dos.e_lfanew,nt) || nt.Signature != IMAGE_NT_SIGNATURE ||
        nt.FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 || nt.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
        nt.FileHeader.TimeDateStamp != expectedTimestamp || nt.OptionalHeader.SizeOfImage != expectedImageSize) {
        diagnostic::puts("[STOP] GameAssembly build markers differ from the analyzed copy."); diagnostic::flush(); return 2;
    }
    diagnostic::printf("[OK] build markers timestamp=0x%08lX image_size=0x%08lX base=%p\n",
        nt.FileHeader.TimeDateStamp, nt.OptionalHeader.SizeOfImage, reinterpret_cast<void*>(base));
    if (!exactDiskProfile(reinterpret_cast<HMODULE>(base))) {
        diagnostic::puts("[STOP] exact disk profile unavailable or mismatched; no old-offset fallback.");
        diagnostic::flush(); return 2;
    }
    diagnostic::puts("[INFO] disk hashes plus PE markers checked; mapped process bytes are not cryptographically attested.");
    U playerType = 0, localClass = 0, localFields = 0, local = 0;
    bool playerTypeReady = read(base+0x111B4FD8, playerType) && pointer(playerType);
    if (!playerTypeReady) diagnostic::puts("[NOT READY] BasePlayer TypeInfo slot is not an initialized class pointer.");
    bool localOk = playerTypeReady &&
        staticFields(base,0x11131CA0,localClass,localFields,"local-player holder") &&
        wrapper(localFields,0x218,realmDecode,local,"local-player") && isPlayer(local,playerType);
    if (local) className(local);
    if (localOk) printDisplayName(local,"[LOCAL PLAYER]");
    diagnostic::printf("[%s] dedicated local object has BasePlayer class/parent identity\n", localOk ? "OK" : "NOT CONFIRMED");

    U entityClass = 0, entityFields = 0, realm = 0, dictionary = 0, list = 0, array = 0;
    PointerSet entityPlayers;
    std::int32_t count = -1;
    std::uint64_t capacity = 0;
    bool entitiesOk = staticFields(base,0x11209710,entityClass,entityFields,"entity holder") &&
        wrapper(entityFields,0x18,realmDecode,realm,"entity realm") &&
        wrapper(realm,0x18,listDecode,dictionary,"entity dictionary") &&
        read(dictionary+0x20,list) && pointer(list) && read(list+0x18,count) &&
        read(list+0x10,array) && pointer(array) && read(array+0x18,capacity) &&
        count >= 0 && count <= 1000000 && capacity <= 1000000 && std::uint64_t(count) <= capacity;
    if (entitiesOk) {
        diagnostic::printf("[OK] entity collection list=%p array=%p count=%d capacity=%llu\n",
            reinterpret_cast<void*>(list), reinterpret_cast<void*>(array), count,
            static_cast<unsigned long long>(capacity));
        int playerObjects = 0, unreadable = 0;
        bool foundLocal = false;
        const int scanned = count < 4096 ? count : 4096;
        diagnostic::printf("[INFO] entity names are runtime class names; listing up to %d entries.\n", scanned);
        for (int i=0; i<scanned; ++i) {
            U entity = 0;
            if (!read(array+0x20+U(i)*8,entity) || (entity && !pointer(entity))) {
                ++unreadable;
                diagnostic::printf("[ENTITY %d] ptr=%p name=<unreadable>\n", i, reinterpret_cast<void*>(entity));
                continue;
            }
            if (!entity) { diagnostic::printf("[ENTITY %d] ptr=null name=<empty>\n", i); continue; }
            const bool player = playerTypeReady && isPlayer(entity,playerType);
            const bool isLocal = localOk && entity == local;
            if (player) { ++playerObjects; entityPlayers.insert(entity); }
            if (isLocal) foundLocal = true;
            U klass = 0;
            char name[160] = {};
            const bool named = readClassName(entity, klass, name);
            diagnostic::printf("[ENTITY %d] ptr=%p class=%p name=%s%s%s%s", i,
                reinterpret_cast<void*>(entity), reinterpret_cast<void*>(klass),
                name[0] ? name : "<unavailable>", named ? "" : " [name read incomplete]",
                player ? " [BasePlayer]" : "", isLocal ? " [LOCAL]" : "");
            if (player) {
                char display[2048] = {};
                bool truncated = false;
                if (readDisplayName(entity,display,truncated))
                    diagnostic::printf(" display_name=\"%s\"%s",display,truncated ? " [truncated]" : "");
                else diagnostic::printf(" display_name=<unavailable>");
            }
            diagnostic::putchar('\n');
            printBuildingCandidate(entity,i);
        }
        diagnostic::printf("[INFO] scanned=%d BasePlayer_class_matches=%d unreadable=%d local_in_scan=%s\n",
            scanned, playerObjects, unreadable, foundLocal ? "YES" : "NOT SEEN");
        if (!foundLocal) diagnostic::puts("[INFO] NOT SEEN is inconclusive; collection can change and scanning is capped at 4096.");
    } else diagnostic::puts("[NOT CONFIRMED] entity collection layout/count could not be validated.");
    const bool playerListOk = validatePlayerCollection(base,playerTypeReady ? playerType : 0,
        localOk ? local : 0,entityPlayers,entitiesOk,entitiesOk && count <= 4096);
    diagnostic::printf("[INFO] separate BasePlayer collection validation=%s\n",playerListOk ? "PASS" : "INCOMPLETE");
    diagnostic::puts("[INFO] 0x67676767 offsets are not used. Runtime snapshot may race game updates.");
    diagnostic::puts(localOk && entitiesOk ? "[PASS] local-player identity and core entity layout checks passed." :
        "[INCOMPLETE] join fully, then invoke ValidateSnapshot again or reload the DLL.");
    diagnostic::flush();
    return localOk && entitiesOk ? 0 : 1;
#endif
}

static DWORD WINAPI worker(void* parameter) {
    ValidateSnapshot();
    const HMODULE instance = static_cast<HMODULE>(parameter);
    HMODULE registered = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(instance), &registered) || registered != instance) {
        diagnostic::puts("[UNLOAD] This DLL is not registered with the Windows loader; use your loader's unload feature.");
        diagnostic::flush();
        return 0;
    }
#ifndef RUST_PREVIEW_APP
    diagnostic::puts("[UNLOAD] Press END while Rust is focused to unload this DLL. Output stays in an existing console.");
#endif
    diagnostic::flush();
#ifndef RUST_PREVIEW_APP
    bool previous = (GetAsyncKeyState(VK_END) & 0x8000) != 0;
#ifdef RUST_CAMERA_DIAGNOSTIC
    diagnostic::puts("[CAMERA TEST] F6 repeats the read-only camera sample while Rust is focused.");
    bool previousSample = (GetAsyncKeyState(VK_F6) & 0x8000) != 0;
#endif
    for (;;) {
        Sleep(100);
        const bool pressed = (GetAsyncKeyState(VK_END) & 0x8000) != 0;
        DWORD foregroundProcess = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &foregroundProcess);
#ifdef RUST_CAMERA_DIAGNOSTIC
        const bool sample = (GetAsyncKeyState(VK_F6) & 0x8000) != 0;
        if (sample && !previousSample && foregroundProcess == GetCurrentProcessId()) ValidateSnapshot();
        previousSample = sample;
#endif
        if (pressed && !previous && foregroundProcess == GetCurrentProcessId()) break;
        previous = pressed;
    }
#endif
    // Wait for any snapshot already printing. Callers must stop invoking exports
    // before requesting unload; no module can safely unload under an external caller.
    {
        OutputLock lock(outputMutex);
        unloading.store(true);
        wchar_t modulePath[32768]{};
        const DWORD length=GetModuleFileNameW(instance,modulePath,32768);
        if(length && length<32768) {
            const std::wstring receiptPath=std::wstring(modulePath)+L".unload.txt";
            unloadReceipt=CreateFileW(receiptPath.c_str(),GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,
                nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
            if(unloadReceipt!=INVALID_HANDLE_VALUE) {
                constexpr char requested[]="Unload requested. Waiting for Windows DLL_PROCESS_DETACH.\r\n";
                DWORD written=0;WriteFile(unloadReceipt,requested,sizeof(requested)-1,&written,nullptr);
                diagnostic::puts("[UNLOAD RECEIPT] See <this DLL path>.unload.txt for the Windows detach result.");
            } else diagnostic::printf("[UNLOAD RECEIPT] Could not create receipt: error=%lu\n",GetLastError());
        }
        diagnostic::puts("[UNLOAD REQUEST] Releasing one DLL load reference. An existing console stays open after successful unload. Extra loader references can keep the DLL loaded.");
        diagnostic::flush();
    }
    if (diagnosticOutput) { CloseHandle(diagnosticOutput); diagnosticOutput = nullptr; }
    if (ownsConsole) {
        FreeConsole();
        for (unsigned i=0; i<3; ++i) SetStdHandle(standardIds[i],previousStandardHandles[i]);
    }
    FreeLibraryAndExitThread(instance,0);
}
BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        // Standalone host sets this to test exports synchronously without a worker.
        char manual[2]{};
        if (!GetEnvironmentVariableA("RUST_VALIDATOR_MANUAL", manual, sizeof(manual))) {
            HANDLE thread = CreateThread(nullptr,0,worker,instance,0,nullptr);
            if (thread) CloseHandle(thread);
        }
    }
    if(reason==DLL_PROCESS_DETACH && unloadReceipt!=INVALID_HANDLE_VALUE) {
        constexpr char detached[]="PASS: Windows delivered DLL_PROCESS_DETACH for dynamic unload.\r\n";
        constexpr char exiting[]="Process exit: this does not prove End unloaded the DLL.\r\n";
        DWORD written=0;
        WriteFile(unloadReceipt,reserved?exiting:detached,
            static_cast<DWORD>(reserved?sizeof(exiting)-1:sizeof(detached)-1),&written,nullptr);
        CloseHandle(unloadReceipt);unloadReceipt=INVALID_HANDLE_VALUE;
    }
    if (reason == DLL_PROCESS_DETACH && diagnosticOutput) {
        CloseHandle(diagnosticOutput);
        diagnosticOutput = nullptr;
    }
    return TRUE;
}
