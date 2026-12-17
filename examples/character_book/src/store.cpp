#include "book.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <set>
#include <stdexcept>
#include <system_error>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace story {
namespace fs = std::filesystem;
using Json = nlohmann::json;
using std::runtime_error;
fs::path default_path() {
#ifdef _WIN32
    const auto* root = _wgetenv(L"LOCALAPPDATA");
    if (root && *root)
        return fs::path(root) / "AriaCharacterBook" / "book.json";
#else
    const auto* root = std::getenv("HOME");
    if (root && *root) {
#ifdef __APPLE__
        return fs::path(root) / "Library/Application Support/AriaCharacterBook/book.json";
#else
        return fs::path(root) / ".local/share/AriaCharacterBook/book.json";
#endif
    }
#endif
    throw runtime_error("无法确定本地数据目录，请指定 --file");
}
namespace {
constexpr std::size_t limit = 32 * 1024 * 1024;
class WriteLock {
#ifdef _WIN32
    HANDLE fd;
#else
    int fd;
#endif
  public:
    explicit WriteLock(fs::path p) {
        p += ".lock";
#ifdef _WIN32
        fd = CreateFileW(p.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                         nullptr);
        if (fd == INVALID_HANDLE_VALUE)
            throw runtime_error("文件正忙或无法上锁");
#else
        fd = ::open(p.c_str(), O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
        if (fd < 0)
            throw runtime_error("无法写入该目录");
        if (flock(fd, LOCK_EX | LOCK_NB) != 0) {
            ::close(fd);
            throw runtime_error("文件正忙，请稍后重试");
        }
#endif
    }
    WriteLock(const WriteLock&) = delete;
    WriteLock& operator=(const WriteLock&) = delete;
    ~WriteLock() {
#ifdef _WIN32
        CloseHandle(fd);
#else
        ::close(fd);
#endif
    }
};
std::string read_bytes(const fs::path& p) {
    if (fs::is_symlink(p))
        throw runtime_error("请用数据文件的真实路径打开");
    if (!fs::exists(p))
        return {};
    std::ifstream in(p, std::ios::binary | std::ios::ate);
    if (!in || !fs::is_regular_file(p))
        throw runtime_error("无法读取数据文件");
    auto length = in.tellg();
    if (length <= 0 || length > static_cast<std::streamoff>(limit))
        throw runtime_error("数据为空或超过 32 MiB，未覆盖原件");
    std::string s(static_cast<std::size_t>(length), '\0');
    in.seekg(0);
    if (!in.read(s.data(), static_cast<std::streamsize>(s.size())))
        throw runtime_error("数据读取不完整");
    return s;
}
void write_atomic(const fs::path& path, const std::string& bytes, bool replace = true) {
    if (bytes.empty() || bytes.size() > limit)
        throw runtime_error("单本数据上限为 32 MiB");
    auto tmp = path;
    tmp += ".writing";
#ifdef _WIN32
    auto h =
        CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        throw runtime_error("无法创建临时文件，原件未动");
    DWORD count = 0;
    bool ok = WriteFile(h, bytes.data(), static_cast<DWORD>(bytes.size()), &count, nullptr) &&
              count == bytes.size() && FlushFileBuffers(h);
    if (!CloseHandle(h))
        ok = false;
    const DWORD flags = MOVEFILE_WRITE_THROUGH | (replace ? MOVEFILE_REPLACE_EXISTING : 0);
    if (!ok || !MoveFileExW(tmp.c_str(), path.c_str(), flags)) {
        DeleteFileW(tmp.c_str());
        throw runtime_error("保存失败，原件未动");
    }
#else
    const int fd = ::open(tmp.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (fd < 0)
        throw runtime_error("无法创建临时文件，请检查目录权限或 .writing 文件");
    std::size_t offset = 0;
    while (offset < bytes.size()) {
        const auto n = ::write(fd, bytes.data() + offset, bytes.size() - offset);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            break;
        offset += static_cast<std::size_t>(n);
    }
    bool ok = offset == bytes.size() && ::fsync(fd) == 0;
    if (::close(fd) != 0)
        ok = false;
    // Publishing a new backup/export must not clobber a competing file.
    if (ok)
        ok = (replace ? ::rename(tmp.c_str(), path.c_str()) : ::link(tmp.c_str(), path.c_str())) == 0;
    if (!replace || !ok)
        ::unlink(tmp.c_str());
    if (!ok)
        throw runtime_error("保存失败，原件未动");
#endif
}
CharacterBook decode(const std::string& bytes) {
    if (bytes.empty())
        return {};
    // A malformed copy must never silently replace good records on the next save.
    std::vector<std::set<std::string>> keys;
    const auto doc = Json::parse(bytes, [&](int depth, Json::parse_event_t event, Json& item) {
        if (depth > 8)
            throw runtime_error("文件嵌套过深");
        if (event == Json::parse_event_t::object_start)
            keys.emplace_back();
        if (event == Json::parse_event_t::object_end)
            keys.pop_back();
        if (event == Json::parse_event_t::key && !keys.back().insert(item.get<std::string>()).second)
            throw runtime_error("存在重复字段，原件未动");
        return true;
    });
    if (!doc.is_object() || doc.size() != 3 || !doc.at("version").is_number_unsigned() ||
        (doc.at("version") != 1 && doc.at("version") != 2) || !doc.at("next").is_number_unsigned() ||
        !doc.at("characters").is_array())
        throw runtime_error("不支持此版本或格式，原件未动");
    const bool legacy = doc.at("version") == 1;
    CharacterBook b;
    b.next = doc.at("next").get<Id>();
    if (!b.next)
        throw runtime_error("无效编号");
    std::set<Id> ids;
    for (const auto& o : doc.at("characters")) {
        if (!o.at("id").is_number_unsigned())
            throw runtime_error("人物编号格式有误");
        if (o.size() != (legacy ? 6u : 7u))
            throw runtime_error("无法识别扩展字段，原件未动");
        Character c{o.at("id").get<Id>(),
                    o.at("name").get<std::string>(),
                    o.at("realm").get<std::string>(),
                    o.at("sect").get<std::string>(),
                    o.at("relations").get<std::string>(),
                    o.at("history").get<std::string>(),
                    legacy ? std::string{} : o.at("tags").get<std::string>()};
        if (!c.id || c.id >= b.next || !ids.insert(c.id).second || trim(c.name).empty())
            throw runtime_error("重复或无效编号，或缺少姓名");
        b.rows.push_back(std::move(c));
    }
    // IDs are stable; normalize the order even if a copy was edited by hand.
    std::ranges::sort(b.rows, std::ranges::less{}, &Character::id);
    return b;
}
} // namespace
std::string encode(const CharacterBook& b) {
    Json rows = Json::array();
    for (auto& c : b.rows)
        rows.push_back({{"id", c.id},
                        {"name", c.name},
                        {"realm", c.realm},
                        {"sect", c.sect},
                        {"relations", c.relations},
                        {"history", c.history},
                        {"tags", c.tags}});
    return Json{{"version", 2}, {"next", b.next}, {"characters", std::move(rows)}}.dump(2) + "\n";
}
BookStore::BookStore(fs::path file) : file_(fs::absolute(std::move(file)).lexically_normal()) {}
CharacterBook BookStore::load() {
    auto bytes = read_bytes(file_);
    auto book = decode(bytes);
    original_ = std::move(bytes);
    loaded_ = true;
    return book;
}
void BookStore::commit(const CharacterBook& next) {
    if (!loaded_)
        throw runtime_error("未读取原文件");
    auto bytes = encode(next);
    if (decode(bytes) != next)
        throw runtime_error("写入校验失败");
    fs::create_directories(file_.parent_path());
    WriteLock lock(file_);
    if (read_bytes(file_) != original_)
        throw runtime_error("文件已被其他窗口或命令修改，请保留草稿并重新打开");
    // First successful edit upgrades the file. Never replace a previous backup.
    if (!original_.empty() && Json::parse(original_).at("version") == 1) {
        auto backup = file_;
        backup += ".v1.bak";
        if (!fs::exists(backup))
            write_atomic(backup, original_, false);
        if (read_bytes(backup) != original_)
            throw runtime_error("旧版备份与源文件不符，已停止升级");
    }
    write_atomic(file_, bytes);
    original_ = std::move(bytes);
}
void BookStore::export_copy(const CharacterBook& current, const fs::path& to) const {
    if (!loaded_)
        throw runtime_error("尚未加载");
    auto target = fs::absolute(to).lexically_normal();
    if (target == file_ || fs::exists(target) || fs::is_symlink(target))
        throw runtime_error("请选择新的导出文件名，不覆盖已有文件");
    WriteLock lock(target);
    if (fs::exists(target))
        throw runtime_error("导出文件已存在");
    write_atomic(target, encode(current), false);
}
} // namespace story
