#include "book.hpp"
#include <filesystem>
#include <iostream>
#include <stdexcept>
using namespace story;
#define EXPECT(x)                                                                                       \
    do {                                                                                                \
        if (!(x))                                                                                       \
            throw std::runtime_error(#x);                                                               \
    } while (false)
int main(int argc, char** argv) {
    try {
        EXPECT(argc == 2);
        const std::filesystem::path path(argv[1]);
        EXPECT(!std::filesystem::exists(path));
        BookFeature f(path);
        EXPECT(!f.dirty.get() && !f.save.can_execute());
        f.name.set("同名");
        f.sect.set("青城");
        f.history.set("故人");
        EXPECT(f.leave(Leave::save));
        auto first = f.selected();
        EXPECT(f.select(0));
        f.name.set("同名");
        f.sect.set("北海");
        EXPECT(f.leave(Leave::save));
        auto second = f.selected();
        EXPECT(first != second);
        f.history.set("未保存草稿");
        EXPECT(!f.select(first, Leave::cancel));
        EXPECT(f.selected() == second && f.dirty.get() && !f.erase.can_execute());
        auto blocked = path;
        blocked += ".writing";
        EXPECT(std::filesystem::create_directory(blocked));
        EXPECT(!f.select(first, Leave::save));
        EXPECT(f.history.get() == "未保存草稿" && f.selected() == second && !f.error.get().empty());
        EXPECT(BookFeature(path).at(second).history.empty());
        EXPECT(f.select(first, Leave::discard));
        EXPECT(f.history.get() == "故人" && !f.dirty.get());
        std::filesystem::remove(blocked);
        BookFeature other(path);
        other.history.set("新版本");
        EXPECT(other.leave(Leave::save));
        f.name.set("另一窗口");
        EXPECT(!f.leave(Leave::save));
        EXPECT(f.dirty.get() && BookFeature(path).at(first).history == "新版本");
        std::cout << "OK: cancel, discard, stale writer, failed save, draft retention\n";
    } catch (const std::exception& ex) {
        std::cerr << ex.what() << '\n';
        return 1;
    }
}
