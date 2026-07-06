#include "ui/Localization.h"

namespace yutask::ui {

void Localization::setLanguage(const std::wstring& language) {
    entries_.clear();
    if (language == L"en") {
        entries_[L"app_title"] = L"YuTask";
        entries_[L"new_task"] = L"New task";
        entries_[L"start"] = L"Start";
        entries_[L"pause"] = L"Pause";
        entries_[L"resume"] = L"Resume";
        entries_[L"finish"] = L"Finish";
        entries_[L"pin"] = L"Pin to overlay";
    } else {
        entries_[L"app_title"] = L"YuTask";
        entries_[L"new_task"] = L"Nova task";
        entries_[L"start"] = L"Iniciar";
        entries_[L"pause"] = L"Pausar";
        entries_[L"resume"] = L"Retomar";
        entries_[L"finish"] = L"Finalizar";
        entries_[L"pin"] = L"Fixar no overlay";
    }
}

std::wstring Localization::get(const std::wstring& key) const {
    const auto it = entries_.find(key);
    return it == entries_.end() ? key : it->second;
}

} // namespace yutask::ui
