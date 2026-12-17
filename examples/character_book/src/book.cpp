#include "book.hpp"
#include <algorithm>
#include <limits>
#include <stdexcept>
#include <string_view>

namespace story {
std::string trim(std::string s) {
    auto first = s.find_first_not_of(" \r\n\t");
    return first == std::string::npos ? std::string{}
                                      : s.substr(first, s.find_last_not_of(" \r\n\t") - first + 1);
}
static std::string fold(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z')
            c += 'a' - 'A';
    return s;
}
std::vector<std::string> split_tags(std::string input) {
    constexpr std::string_view comma = "，";
    for (std::size_t at = 0; (at = input.find(comma, at)) != std::string::npos; ++at)
        input.replace(at, comma.size(), 1, ',');
    std::vector<std::string> labels;
    for (std::size_t pos = 0; pos < input.size();) {
        const auto end = input.find(',', pos);
        auto value = trim(input.substr(pos, end - pos));
        if (!value.empty() && std::ranges::find(labels, value) == labels.end())
            labels.push_back(std::move(value));
        if (end == std::string::npos)
            break;
        pos = end + 1;
    }
    return labels;
}
BookFeature::BookFeature(std::filesystem::path path) : store_(std::move(path)), book_(store_.load()) {
    if (!book_.rows.empty())
        edit(book_.rows.front());
}
Character BookFeature::draft() const {
    return {selected(), name.get(), realm.get(), sect.get(), relations.get(), history.get(), tags.get()};
}
const Character& BookFeature::at(Id id) const {
    auto it = std::ranges::lower_bound(book_.rows, id, std::ranges::less{}, &Character::id);
    if (it == book_.rows.end() || it->id != id)
        throw std::runtime_error("人物编号不存在");
    return *it;
}
void BookFeature::edit(const Character& row) {
    aria::batch([&] {
        saved_.set(row);
        name.set(row.name);
        realm.set(row.realm);
        sect.set(row.sect);
        relations.set(row.relations);
        history.set(row.history);
        tags.set(row.tags);
        error.set("");
    });
}
std::vector<Id> BookFeature::matching() const {
    (void)revision_.get();
    const auto key = fold(trim(query.get()));
    const auto sect_key = fold(trim(sect_filter.get()));
    const auto tag_key = fold(trim(tag_filter.get()));
    std::vector<Id> result;
    for (const auto& r : book_.rows) {
        if (!sect_key.empty() && fold(r.sect) != sect_key)
            continue;
        if (!tag_key.empty()) {
            auto labels = split_tags(r.tags);
            if (std::ranges::none_of(labels, [&](const auto& s) { return fold(s) == tag_key; }))
                continue;
        }
        if (key.empty() || fold(r.name + "\n" + r.realm + "\n" + r.sect + "\n" + r.relations + "\n" +
                                r.history + "\n" + r.tags)
                                   .find(key) != std::string::npos)
            result.push_back(r.id);
    }
    return result;
}
void BookFeature::persist(bool remove) {
    try {
        auto next = book_;
        auto row = draft();
        if (remove) {
            if (std::erase_if(next.rows, [&](auto& x) { return x.id == row.id; }) != 1)
                throw std::runtime_error("人物不存在");
            row = next.rows.empty() ? Character{} : next.rows.front();
        } else {
            row.name = trim(row.name);
            row.realm = trim(row.realm);
            row.sect = trim(row.sect);
            auto labels = split_tags(row.tags);
            row.tags.clear();
            for (auto& value : labels) {
                if (!row.tags.empty())
                    row.tags += ", ";
                row.tags += value;
            }
            if (row.name.empty())
                throw std::runtime_error("请先填写姓名");
            if (row.id == 0) {
                if (next.next == std::numeric_limits<Id>::max())
                    throw std::runtime_error("编号已用尽");
                row.id = next.next++;
                next.rows.push_back(row);
            } else {
                auto it = std::ranges::find(next.rows, row.id, &Character::id);
                if (it == next.rows.end())
                    throw std::runtime_error("原人物不存在");
                *it = row;
            }
        }
        store_.commit(next);
        book_ = std::move(next);
        aria::batch([&] {
            edit(row);
            revision_.set(revision_.get() + 1);
        });
    } catch (const std::exception& e) {
        error.set(e.what());
    }
}
bool BookFeature::leave(Leave decision) {
    if (!dirty.get())
        return true;
    if (decision == Leave::cancel)
        return false;
    if (decision == Leave::discard) {
        edit(saved_.get());
        return true;
    }
    if (!save.can_execute()) {
        error.set("请先填写姓名");
        return false;
    }
    save.execute();
    return !dirty.get() && error.get().empty();
}
bool BookFeature::select(Id id, Leave decision) {
    if (id)
        (void)at(id);
    if (!leave(decision))
        return false;
    edit(id ? at(id) : Character{});
    return true;
}
void BookFeature::export_copy(const std::filesystem::path& to) const {
    if (dirty.get())
        throw std::runtime_error("请先保存或放弃当前修改");
    store_.export_copy(book_, to);
}
} // namespace story
