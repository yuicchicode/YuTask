#pragma once

#include <string>
#include <unordered_map>

namespace yutask::ui {

class Localization {
public:
    void setLanguage(const std::wstring& language);
    std::wstring get(const std::wstring& key) const;

private:
    std::unordered_map<std::wstring, std::wstring> entries_;
};

} // namespace yutask::ui
