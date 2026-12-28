#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "app/pages/items_page.h"
#include "app/pages/note_card_page.h"
#include "notes/items_store.h"
#include "qya/ui/ui.h"

namespace app {

// 独立便签 / 待办 / 日历产品外壳。
class NotesHost {
public:
    NotesHost();
    ~NotesHost();

    NotesHost(const NotesHost&) = delete;
    NotesHost& operator=(const NotesHost&) = delete;

    bool start();
    void shutdown();

private:
    struct StickyCard {
        std::uint32_t noteId = 0;
        std::unique_ptr<ui::ext::GlassWindowHost> window;
        std::unique_ptr<NoteCardPage> page;
    };

    void checkReminders();
    void pollToastActivation();
    void syncStickyCard(std::uint32_t noteId);
    void closeStickyCard(std::uint32_t noteId, bool clearStickyFlag);
    void refreshStickyCards();
    StickyCard* findStickyCard(std::uint32_t noteId);

    core::ItemsStore store_;
    std::unique_ptr<ui::ext::GlassWindowHost> window_;
    std::unique_ptr<ItemsPage> page_;
    ui::platform::Timer reminderTimer_;
    std::vector<std::unique_ptr<StickyCard>> stickyCards_;
    ui::platform::Timer stickyCloseTimer_;
};

} // namespace app