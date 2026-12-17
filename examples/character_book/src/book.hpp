#pragma once
#include <aria/command.hpp>
#include <aria/property.hpp>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace story {
using Id = std::uint64_t;
using Text = aria::Property<std::string>;
struct Character {
    Id id{};
    std::string name, realm, sect, relations, history, tags;
    bool operator==(const Character&) const = default;
};
struct CharacterBook {
    Id next = 1;
    std::vector<Character> rows;
    bool operator==(const CharacterBook&) const = default;
};
std::filesystem::path default_path();
std::string encode(const CharacterBook& book);
std::string trim(std::string value);
std::vector<std::string> split_tags(std::string input);
class BookStore {
    std::filesystem::path file_;
    std::string original_;
    bool loaded_ = false;

  public:
    explicit BookStore(std::filesystem::path file);
    CharacterBook load();
    void commit(const CharacterBook& next);
    void export_copy(const CharacterBook& current, const std::filesystem::path& to) const;
    const auto& path() const {
        return file_;
    }
};

enum class Leave { save, discard, cancel };
class BookFeature final {
    BookStore store_;
    CharacterBook book_;
    aria::Property<Character> saved_;
    aria::Property<unsigned> revision_{0};
    void edit(const Character& row);
    void persist(bool remove);

  public:
    Text name, realm, sect, relations, history, tags, query, sect_filter, tag_filter, error;
    aria::Computed<bool> dirty{[this] { return draft() != saved_.get(); }};
    aria::Computed<std::vector<Id>> visible{[this] { return matching(); }};
    aria::Command<> save{[this] { persist(false); },
                         [this] { return dirty.get() && !trim(name.get()).empty(); }};
    aria::Command<> erase{[this] { persist(true); }, [this] { return selected() != 0 && !dirty.get(); }};
    explicit BookFeature(std::filesystem::path path);
    Character draft() const;
    Id selected() const {
        return saved_.get_ref().id;
    }
    const Character& at(Id id) const;
    const CharacterBook& book() const {
        return book_;
    }
    const auto& path() const {
        return store_.path();
    }
    std::vector<Id> matching() const;
    bool leave(Leave decision);
    bool select(Id id, Leave decision = Leave::cancel);
    void export_copy(const std::filesystem::path& to) const;
};
} // namespace story
