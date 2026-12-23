#pragma once

#include <memory>

#include "app/pages/items_page.h"
#include "notes/items_store.h"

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
    core::ItemsStore store_;
    std::unique_ptr<ui::ext::GlassWindowHost> window_;
    std::unique_ptr<ItemsPage> page_;
};

} // namespace app