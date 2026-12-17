#include "book.hpp"
#include <charconv>
#include <iostream>
#include <map>
#include <stdexcept>
#include <utility>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#endif

using namespace story;
using namespace std;
namespace fs = std::filesystem;
namespace {
fs::path path_of(const string& utf8) {
    return fs::path(std::u8string(utf8.begin(), utf8.end()));
}
void usage() {
    cout << "人物簿  |  book [--file PATH] COMMAND [OPTIONS]\n"
            "  add --name 姓名 [--realm 境界] [--sect 门派] [--relations 关系] [--history 经历]\n"
            "      [--tags 主角,剑修]    edit ID [同上，未填字段保留]\n"
            "  list [--query 关键词] [--sect 门派] [--tag 标签]\n"
            "  show ID    export 新文件.json\n"
            "  remove ID --confirm      path\n"
            "读取与写入为 UTF-8，list/show/add/edit 输出 JSON。\n";
}
int run(vector<string> a) {
    if (a.empty() || a[0] == "--help" || a[0] == "help") {
        usage();
        return 0;
    }
    size_t i = 0;
    auto take = [&]() -> string {
        if (i >= a.size())
            throw invalid_argument("缺少参数，请查看 book --help");
        return a[i++];
    };
    fs::path path;
    if (a.front() == "--file") {
        ++i;
        path = path_of(take());
    } else
        path = default_path();
    if (path.empty())
        throw invalid_argument("文件名为空");
    const auto op = take();
    if (op == "path" && i == a.size()) {
        auto u = fs::absolute(path).u8string();
        cout << string(u.begin(), u.end()) << '\n';
        return 0;
    }
    BookFeature feature(path);
    if (op == "export") {
        auto target = path_of(take());
        if (i != a.size())
            throw invalid_argument("多余参数");
        feature.export_copy(target);
        return 0;
    }
    if (op == "edit" || op == "show" || op == "remove") {
        const auto s = take();
        Id id = 0;
        auto [end, ec] = from_chars(s.data(), s.data() + s.size(), id);
        if (!id || ec != errc{} || end != s.data() + s.size())
            throw invalid_argument("编号必须为正整数");
        feature.select(id);
    } else if (op == "add")
        feature.select(0);
    else if (op != "list")
        throw invalid_argument("未知操作，请查看 book --help");
    if (op == "remove") {
        if (take() != "--confirm" || i != a.size())
            throw invalid_argument("删除需要 --confirm");
        feature.erase.execute();
        if (!feature.error.get().empty())
            throw runtime_error(feature.error.get());
        return 0;
    }
    map<string, Text*> fields;
    if (op == "list")
        fields = {{"--query", &feature.query},
                  {"--sect", &feature.sect_filter},
                  {"--tag", &feature.tag_filter}};
    if (op == "add" || op == "edit")
        fields = {{"--name", &feature.name},       {"--realm", &feature.realm},
                  {"--sect", &feature.sect},       {"--relations", &feature.relations},
                  {"--history", &feature.history}, {"--tags", &feature.tags}};
    while (i < a.size()) {
        auto key = take();
        auto pos = fields.find(key);
        if (pos == fields.end())
            throw invalid_argument("未知或重复的字段：" + key);
        pos->second->set(take());
        fields.erase(pos);
    }
    if (op == "add" || op == "edit") {
        if (trim(feature.name.get()).empty())
            throw invalid_argument("姓名不能为空");
        if (!feature.leave(Leave::save))
            throw runtime_error(feature.error.get());
    }
    CharacterBook result;
    result.next = feature.book().next;
    if (op == "list")
        for (auto id : feature.visible.get())
            result.rows.push_back(feature.at(id));
    else
        result.rows.push_back(feature.at(feature.selected()));
    cout << encode(result);
    return cout ? 0 : 1;
}
} // namespace
int main(int argc, char** argv) {
    try {
        vector<string> args;
#ifdef _WIN32
        (void)argv;
        auto wide = CommandLineToArgvW(GetCommandLineW(), &argc);
        if (!wide)
            return 1;
        for (int i = 1; i < argc; ++i) {
            auto s = fs::path(wide[i]).u8string();
            args.emplace_back(s.begin(), s.end());
        }
        LocalFree(wide);
        SetConsoleOutputCP(CP_UTF8);
#else
        args.assign(argv + 1, argv + argc);
#endif
        return run(std::move(args));
    } catch (const invalid_argument& e) {
        cerr << e.what() << '\n';
        return 2;
    } catch (const exception& e) {
        cerr << e.what() << '\n';
        return 1;
    }
}
