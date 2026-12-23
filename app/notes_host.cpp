#include "app/notes_host.h"

#include <windows.h>

#include <algorithm>

#include "config/config_store.h"
#include "qya/ui/ui.h"

namespace app {

NotesHost::NotesHost() = default;

NotesHost::~NotesHost() { shutdown(); }

bool NotesHost::start()
{
    store_.parseTodos(infra::ConfigStore::loadText(infra::ConfigStore::todosPath()));
    store_.parseNotes(infra::ConfigStore::loadText(infra::ConfigStore::notesPath()));

    page_ = std::make_unique<ItemsPage>();
    page_->setStore(&store_);
    page_->setOnTodosChanged([this] {
        infra::ConfigStore::saveText(infra::ConfigStore::todosPath(), store_.serializeTodos());
    });
    page_->setOnNotesChanged([this] {
        infra::ConfigStore::saveText(infra::ConfigStore::notesPath(), store_.serializeNotes());
    });
    page_->setOnClose([] {
        if (HWND window = GetActiveWindow()) {
            PostMessageW(window, WM_CLOSE, 0, 0);
        }
    });

    const ui::theme::Tokens& t = ui::theme::tokens();
    ui::platform::WindowDesc desc;
    desc.width = ItemsPage::kWidth;
    desc.height = ItemsPage::kHeight;
    desc.margin = t.windowMargin;
    desc.topMost = false;
    desc.toolWindow = true;
    desc.draggable = true;
    desc.snapToWorkArea = true;
    desc.snapThreshold = 28.0f;
    desc.quitOnDestroy = true;
    desc.title = L"青芽便签待办";

    window_ = std::make_unique<ui::ext::GlassWindowHost>(desc);
    window_->usePageGlass(true);
    window_->setRoot(page_.get());
    if (!window_->create()) {
        window_.reset();
        page_.reset();
        return false;
    }

    RECT workArea{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);
    const float scale = window_->dpiScale();
    const float physicalW = (desc.width + desc.margin * 2.0f) * scale;
    const float physicalH = (desc.height + desc.margin * 2.0f) * scale;
    const float left = static_cast<float>(workArea.left);
    const float top = static_cast<float>(workArea.top);
    const float workW = static_cast<float>(workArea.right - workArea.left);
    const float workH = static_cast<float>(workArea.bottom - workArea.top);
    window_->moveTo(left + std::max(0.0f, (workW - physicalW) * 0.5f),
                    top + std::max(0.0f, (workH - physicalH) * 0.5f));
    window_->show();
    return true;
}

void NotesHost::shutdown()
{
    window_.reset();
    page_.reset();
}

} // namespace app