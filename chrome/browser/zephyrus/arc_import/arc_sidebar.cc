// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/zephyrus/arc_import/arc_sidebar.h"

#include <array>
#include <map>
#include <set>
#include <utility>

#include "base/base_paths.h"
#include "base/files/file_enumerator.h"
#include "base/files/file_util.h"
#include "base/json/json_reader.h"
#include "base/memory/raw_ptr.h"
#include "base/path_service.h"
#include "base/strings/string_split.h"
#include "base/strings/string_util.h"
#include "base/strings/utf_string_conversions.h"
#include "base/values.h"
#include "build/build_config.h"

namespace zephyrus::arc {

namespace {

// Trimmed, capped, and empty -> nullopt.
std::optional<std::u16string> Named(const std::string* text, size_t cap) {
  if (!text) {
    return std::nullopt;
  }
  std::u16string out;
  base::TrimWhitespace(base::UTF8ToUTF16(*text), base::TRIM_ALL, &out);
  if (out.empty()) {
    return std::nullopt;
  }
  if (out.size() > cap) {
    out.resize(cap);
  }
  return out;
}

// An http(s) address with any user name or password in it left behind.
GURL Page(const std::string* text) {
  if (!text) {
    return GURL();
  }
  GURL url(*text);
  if (!url.is_valid() || !url.SchemeIsHTTPOrHTTPS()) {
    return GURL();
  }
  if (url.has_username() || url.has_password()) {
    GURL::Replacements strip;
    strip.ClearUsername();
    strip.ClearPassword();
    url = url.ReplaceComponents(strip);
  }
  return url;
}

// "Default", or the profile folder: {"default": {}} or
// {"custom": {"_0": {"directoryBasename": "Profile 1"}}}.
std::string ProfileName(const base::Value* value) {
  const base::DictValue* dict = value ? value->GetIfDict() : nullptr;
  const base::DictValue* custom = dict ? dict->FindDict("custom") : nullptr;
  if (!custom) {
    return "Default";
  }
  const base::DictValue* inner = custom->FindDict("_0");
  const std::string* base_name =
      (inner ? inner : custom)->FindString("directoryBasename");
  if (!base_name || base_name->empty()) {
    return "Default";
  }
  // A folder name, never a path: anything else is not a profile Arc made.
  if (base_name->find_first_of("/\\:") != std::string::npos ||
      base_name->size() > 64) {
    return "Default";
  }
  return *base_name;
}

// The id that follows `label` in a space's list of containers. Arc has
// written the label as a string and, lately, as an object keyed by it.
const std::string* ContainerAfter(const base::ListValue* list,
                                  std::string_view label) {
  if (!list) {
    return nullptr;
  }
  for (size_t i = 0; i + 1 < list->size(); ++i) {
    const base::Value& entry = (*list)[i];
    const bool matches =
        (entry.is_string() && entry.GetString() == label) ||
        (entry.is_dict() && entry.GetDict().Find(label));
    if (matches && (*list)[i + 1].is_string()) {
      return &(*list)[i + 1].GetString();
    }
  }
  return nullptr;
}

class Reader {
 public:
  explicit Reader(const base::DictValue& main) {
    if (const base::ListValue* items = main.FindList("items")) {
      for (const base::Value& item : *items) {
        const base::DictValue* dict = item.GetIfDict();
        const std::string* id = dict ? dict->FindString("id") : nullptr;
        if (id) {
          items_.emplace(*id, dict);
        }
      }
    }
  }

  // What a container holds, in order: tabs and folders. Each item is taken
  // once (a damaged file can list a child twice, or make a loop).
  std::vector<Pinned> Under(const std::string& id) {
    std::vector<Pinned> out;
    for (const std::string& child : Children(id)) {
      const base::DictValue* item = Take(child);
      if (!item) {
        continue;
      }
      const base::DictValue* data = item->FindDict("data");
      if (!data) {
        continue;
      }
      if (std::optional<Tab> tab = TabOf(*item, *data)) {
        out.push_back({std::move(tab), std::nullopt});
      } else if (data->Find("list")) {
        Folder folder;
        folder.title = Named(item->FindString("title"), kMaxTitleLength)
                           .value_or(u"Folder");
        Flatten(child, /*depth=*/1, folder.tabs);
        if (!folder.tabs.empty()) {
          out.push_back({std::nullopt, std::move(folder)});
        }
      }
    }
    return out;
  }

  // Only the tabs under a container (favourites have no folders).
  std::vector<Tab> TabsUnder(const std::string& id) {
    std::vector<Tab> out;
    Flatten(id, /*depth=*/0, out);
    return out;
  }

 private:
  std::vector<std::string> Children(const std::string& id) const {
    std::vector<std::string> out;
    auto it = items_.find(id);
    if (it == items_.end()) {
      return out;
    }
    if (const base::ListValue* ids = it->second->FindList("childrenIds")) {
      for (const base::Value& child : *ids) {
        if (child.is_string()) {
          out.push_back(child.GetString());
        }
      }
    }
    return out;
  }

  const base::DictValue* Take(const std::string& id) {
    if (tabs_ >= kMaxTabs || !taken_.insert(id).second) {
      return nullptr;
    }
    auto it = items_.find(id);
    return it == items_.end() ? nullptr : it->second.get();
  }

  std::optional<Tab> TabOf(const base::DictValue& item,
                           const base::DictValue& data) {
    const base::DictValue* tab = data.FindDict("tab");
    if (!tab) {
      return std::nullopt;
    }
    GURL url = Page(tab->FindString("savedURL"));
    if (!url.is_valid()) {
      return std::nullopt;
    }
    ++tabs_;
    // A name the person typed for the tab wins over the page's own title.
    std::optional<std::u16string> title =
        Named(item.FindString("title"), kMaxTitleLength);
    if (!title) {
      title = Named(tab->FindString("savedTitle"), kMaxTitleLength);
    }
    return Tab{title.value_or(base::UTF8ToUTF16(url.host())), std::move(url)};
  }

  void Flatten(const std::string& id, size_t depth, std::vector<Tab>& out) {
    if (depth >= kMaxFolderDepth) {
      return;
    }
    for (const std::string& child : Children(id)) {
      const base::DictValue* item = Take(child);
      const base::DictValue* data = item ? item->FindDict("data") : nullptr;
      if (!data) {
        continue;
      }
      if (std::optional<Tab> tab = TabOf(*item, *data)) {
        out.push_back(std::move(*tab));
      } else if (data->Find("list")) {
        Flatten(child, depth + 1, out);
      }
    }
  }

  std::map<std::string, raw_ptr<const base::DictValue>> items_;
  std::set<std::string> taken_;
  size_t tabs_ = 0;
};

}  // namespace

size_t Sidebar::TabCount() const {
  size_t count = favorites.size();
  for (const Space& space : spaces) {
    for (const Pinned& entry : space.pinned) {
      count += entry.tab ? 1 : entry.folder->tabs.size();
    }
  }
  return count;
}

size_t Sidebar::FolderCount() const {
  size_t count = 0;
  for (const Space& space : spaces) {
    for (const Pinned& entry : space.pinned) {
      count += entry.folder ? 1 : 0;
    }
  }
  return count;
}

std::optional<Sidebar> ParseSidebar(std::string_view json) {
  if (json.size() > kMaxFileBytes) {
    return std::nullopt;
  }
  std::optional<base::DictValue> top =
      base::JSONReader::ReadDict(json, base::JSON_PARSE_RFC);
  if (!top) {
    return std::nullopt;
  }
  const base::DictValue* sidebar = top->FindDict("sidebar");
  const base::ListValue* containers =
      sidebar ? sidebar->FindList("containers") : nullptr;
  if (!containers) {
    return std::nullopt;
  }
  const base::DictValue* main = nullptr;
  for (const base::Value& container : *containers) {
    if (container.is_dict() && container.GetDict().Find("spaces")) {
      main = &container.GetDict();
      break;
    }
  }
  if (!main) {
    return std::nullopt;
  }

  Reader reader(*main);
  Sidebar out;
  if (const base::ListValue* spaces = main->FindList("spaces")) {
    for (const base::Value& value : *spaces) {
      const base::DictValue* space = value.GetIfDict();
      if (!space || out.spaces.size() >= kMaxSpaces) {
        continue;
      }
      Space result;
      result.name =
          Named(space->FindString("title"), kMaxNameLength).value_or(u"Space");
      result.profile = ProfileName(space->Find("profile"));
      if (const base::DictValue* icon =
              space->FindDictByDottedPath("customInfo.iconType")) {
        if (std::optional<std::u16string> emoji =
                Named(icon->FindString("emoji_v2"), 16)) {
          result.emoji = *emoji;
        }
        if (const std::string* arc_icon = icon->FindString("icon")) {
          result.arc_icon = base::ToLowerASCII(arc_icon->substr(0, 32));
        }
      }
      const std::string* pinned =
          ContainerAfter(space->FindList("newContainerIDs"), "pinned");
      if (!pinned) {
        pinned = ContainerAfter(space->FindList("containerIDs"), "pinned");
      }
      if (pinned) {
        result.pinned = reader.Under(*pinned);
      }
      out.spaces.push_back(std::move(result));
    }
  }

  // The favourites: a profile, then its container's id.
  if (const base::ListValue* tops = main->FindList("topAppsContainerIDs")) {
    for (size_t i = 0; i + 1 < tops->size(); ++i) {
      if ((*tops)[i].is_string() || !(*tops)[i + 1].is_string()) {
        continue;
      }
      for (Tab& tab : reader.TabsUnder((*tops)[i + 1].GetString())) {
        out.favorites.push_back(std::move(tab));
      }
    }
  }
  return out;
}

std::vector<base::FilePath> FindSidebarFiles() {
  std::vector<base::FilePath> found;
#if BUILDFLAG(IS_WIN)
  base::FilePath local;
  if (!base::PathService::Get(base::DIR_LOCAL_APP_DATA, &local)) {
    return found;
  }
  const base::FilePath::StringType kFile = FILE_PATH_LITERAL(
      "StorableSidebar.json");
  // The Store / installer build is a packaged app: its data is under its
  // package folder, whose name ends in a publisher hash we do not assume.
  base::FileEnumerator packages(local.Append(FILE_PATH_LITERAL("Packages")),
                                /*recursive=*/false,
                                base::FileEnumerator::DIRECTORIES,
                                FILE_PATH_LITERAL("TheBrowserCompany.Arc*"));
  for (base::FilePath dir = packages.Next(); !dir.empty();
       dir = packages.Next()) {
    base::FilePath file = dir.Append(FILE_PATH_LITERAL("LocalCache"))
                              .Append(FILE_PATH_LITERAL("Local"))
                              .Append(FILE_PATH_LITERAL("Arc"))
                              .Append(kFile);
    if (base::PathExists(file)) {
      found.push_back(std::move(file));
    }
  }
  base::FilePath plain = local.Append(FILE_PATH_LITERAL("Arc")).Append(kFile);
  if (base::PathExists(plain)) {
    found.push_back(std::move(plain));
  }
#endif
  return found;
}

std::optional<Sidebar> ReadSidebarFile(const base::FilePath& path) {
  std::optional<int64_t> size = base::GetFileSize(path);
  if (!size || *size < 0 || static_cast<size_t>(*size) > kMaxFileBytes) {
    return std::nullopt;
  }
  std::string text;
  if (!base::ReadFileToStringWithMaxSize(path, &text, kMaxFileBytes)) {
    return std::nullopt;
  }
  return ParseSidebar(text);
}

std::string IconKeyForSpace(const Space& space) {
  // Arc's own icons, by the name the file gives them.
  static constexpr std::pair<std::string_view, std::string_view> kByArcIcon[] =
      {{"construction", "code"}, {"people", "social"}, {"star", "starred"},
       {"bulb", "idea"},         {"leaf", "leaf"},     {"pizza", "food"}};
  for (const auto& [arc, key] : kByArcIcon) {
    if (space.arc_icon == arc) {
      return std::string(key);
    }
  }

  // Emoji, compared without the variation selector Arc writes on some.
  static constexpr std::pair<std::string_view, std::string_view> kByEmoji[] = {
      {"work", "\xF0\x9F\x92\xBC \xF0\x9F\x91\x94 \xF0\x9F\x93\x8A \xF0\x9F\x8F\xA2"},
      {"home", "\xF0\x9F\x8F\xA0 \xF0\x9F\x8F\xA1 \xF0\x9F\x9B\x8B"},
      {"laptop", "\xF0\x9F\x92\xBB \xF0\x9F\x96\xA5"},
      {"terminal", "\xE2\x8C\xA8"},
      {"code", "\xF0\x9F\x9B\xA0 \xF0\x9F\x94\xA7 \xE2\x9A\x99 \xF0\x9F\xA7\x91\xE2\x80\x8D\xF0\x9F\x92\xBB"},
      {"starred", "\xE2\x9C\xA8 \xE2\xAD\x90 \xF0\x9F\x8C\x9F \xF0\x9F\xA4\x96"},
      {"idea", "\xF0\x9F\x92\xA1 \xF0\x9F\xA7\xA0"},
      {"gaming", "\xF0\x9F\x8E\xAE \xF0\x9F\x95\xB9 \xF0\x9F\x91\xBE"},
      {"coffee", "\xE2\x98\x95 \xF0\x9F\x8D\xB5"},
      {"music", "\xF0\x9F\x8E\xB5 \xF0\x9F\x8E\xB6 \xF0\x9F\x8E\xA7 \xF0\x9F\x8E\xB8"},
      {"tv", "\xF0\x9F\x8E\xAC \xF0\x9F\x8D\xBF \xF0\x9F\x93\xBA \xF0\x9F\x8E\xA5"},
      {"design", "\xF0\x9F\x8E\xA8 \xF0\x9F\x96\x8C \xE2\x9C\x8F"},
      {"photos", "\xF0\x9F\x93\xB7 \xF0\x9F\x93\xB8"},
      {"reading", "\xF0\x9F\x93\x9A \xF0\x9F\x93\x96 \xF0\x9F\x93\x95 \xF0\x9F\x93\x98"},
      {"news", "\xF0\x9F\x93\xB0"},
      {"study", "\xF0\x9F\x8E\x93 \xF0\x9F\x8F\xAB \xE2\x9C\x8D"},
      {"shopping", "\xF0\x9F\x9B\x92 \xF0\x9F\x9B\x8D"},
      {"wallet", "\xF0\x9F\x92\xB8 \xF0\x9F\x92\xB0 \xF0\x9F\x92\xB3"},
      {"travel", "\xE2\x9C\x88 \xF0\x9F\xA7\xB3 \xF0\x9F\x8C\x8D \xF0\x9F\x8C\x8E \xF0\x9F\x8C\x8F \xF0\x9F\x97\xBA \xF0\x9F\x8F\x96 \xF0\x9F\x8C\xB4"},
      {"fitness", "\xF0\x9F\x8F\x8B \xF0\x9F\x92\xAA \xF0\x9F\x8F\x83 \xE2\x9A\xBD \xF0\x9F\x8F\x80"},
      {"leaf", "\xF0\x9F\x8C\xBF \xF0\x9F\x8C\xB1 \xF0\x9F\x8D\x83 \xF0\x9F\x8C\xB8 \xF0\x9F\x8C\xB3"},
      {"health", "\xE2\x9D\xA4 \xF0\x9F\x92\x96 \xF0\x9F\x92\x95"},
      {"food", "\xF0\x9F\x8D\x95 \xF0\x9F\x8D\x94 \xF0\x9F\x8D\x9C"},
      {"mail", "\xE2\x9C\x89 \xF0\x9F\x93\xA7 \xF0\x9F\x93\xAC"},
      {"rocket", "\xF0\x9F\x9A\x80"},
  };
  if (!space.emoji.empty()) {
    std::u16string bare;
    for (char16_t c : space.emoji) {
      if (c != 0xFE0F) {
        bare.push_back(c);
      }
    }
    const std::string emoji = base::UTF16ToUTF8(bare);
    for (const auto& [key, list] : kByEmoji) {
      for (std::string_view candidate :
           base::SplitStringPiece(list, " ", base::TRIM_WHITESPACE,
                                  base::SPLIT_WANT_NONEMPTY)) {
        if (emoji == candidate) {
          return std::string(key);
        }
      }
    }
  }

  // Whole words of the name; the start of a word for the longer keys, so
  // "ai" never matches inside "maison".
  static constexpr std::pair<std::string_view, std::string_view> kByWord[] = {
      {"work", "work job office client clients"},
      {"home", "home personal family perso"},
      {"code", "code dev github eng engineering"},
      {"starred", "ai gpt claude llm"},
      {"study", "school study studies course uni college"},
      {"reading", "read reading research"},
      {"news", "news"},
      {"design", "design art creative figma"},
      {"music", "music"},
      {"gaming", "game games gaming"},
      {"shopping", "shop shopping"},
      {"finance", "money finance"},
      {"travel", "travel trip trips"},
      {"fitness", "sport sports gym fitness"},
      {"tv", "film films movie movies video videos watch"},
      {"social", "social friends"},
      {"mail", "mail email"},
  };
  const std::string lower = base::ToLowerASCII(base::UTF16ToUTF8(space.name));
  std::vector<std::string> words;
  std::string word;
  for (char c : lower + " ") {
    if (base::IsAsciiAlphaNumeric(c)) {
      word.push_back(c);
    } else if (!word.empty()) {
      words.push_back(std::move(word));
      word.clear();
    }
  }
  for (const auto& [key, list] : kByWord) {
    for (std::string_view candidate :
         base::SplitStringPiece(list, " ", base::TRIM_WHITESPACE,
                                base::SPLIT_WANT_NONEMPTY)) {
      for (const std::string& w : words) {
        if (w == candidate ||
            (candidate.size() >= 4 && base::StartsWith(w, candidate))) {
          return std::string(key);
        }
      }
    }
  }
  return std::string();
}

}  // namespace zephyrus::arc
