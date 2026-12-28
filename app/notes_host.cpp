#include "app/notes_host.h"
#include "app/pages/note_palette.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <memory>

#include "config/config_store.h"
#include "qya/ui/ui.h"
#include "render/painter.h"
#include "reminder/reminder_toast.h"
#include "reminder/windows_toast.h"
#include "reminder/toast_activation.h"

namespace app {

namespace {
void applyStickyBackdrop(ui::ext::GlassWindowHost* window, int color)
{
    if (window == nullptr) {
        return;
    }
    if (color > 0) {
        const ui::Color bg = noteTintBg(color);
        const ui::Color border = noteTintBorder(color);
        window->setBackdrop([bg, border](ui::Painter& painter, const ui::Rect& rect) {
            const ui::theme::Tokens& t = ui::theme::tokens();
            painter.fillRoundRect(rect, t.glassRadius, bg);
            painter.strokeRoundRect(ui::Rect::fromLTRB(rect.x + 0.75f, rect.y + 0.75f, rect.right() - 0.75f,
                                                       rect.bottom() - 0.75f),
                                    t.glassRadius, border, 1.5f);
        });
    } else {
        window->setBackdrop([](ui::Painter& painter, const ui::Rect& rect) {
            const ui::theme::Tokens& t = ui::theme::tokens();
            painter.fillRoundRectGradient(rect, t.glassRadius, t.pageGlassTop, t.pageGlassBot);
        });
    }
    window->requestRepaint();
}
}

namespace {
bool dndActive(const core::ItemsStore& store)
{
    if (store.setting(L"notify_dnd", L"0") != L"1") {
        return false;
    }
    int startHour = 22, startMinute = 0, endHour = 8, endMinute = 0;
    swscanf_s(store.setting(L"notify_dnd_start", L"22:00").c_str(), L"%d:%d", &startHour, &startMinute);
    swscanf_s(store.setting(L"notify_dnd_end", L"08:00").c_str(), L"%d:%d", &endHour, &endMinute);
    SYSTEMTIME st{};
    GetLocalTime(&st);
    const int now = st.wHour * 60 + st.wMinute;
    const int start = startHour * 60 + startMinute;
    const int end = endHour * 60 + endMinute;
    if (start <= end) {
        return now >= start && now < end;
    }
    return now >= start || now < end;
}
} // namespace

NotesHost::NotesHost() = default;

NotesHost::~NotesHost() { shutdown(); }

bool NotesHost::start()
{
    const bool dbOpened = store_.openDatabase(infra::ConfigStore::databasePath());
    if (!dbOpened || !store_.databaseHadContent()) {
        bool migrated = false;
        const std::wstring legsTodos = infra::ConfigStore::loadText(infra::ConfigStore::todosPath());
        if (!legsTodos.empty()) {
            store_.parseTodos(legsTodos);
            migrated = true;
        }
        const std::wstring legsNotes = infra::ConfigStore::loadText(infra::ConfigStore::notesPath());
        if (!legsNotes.empty()) {
            store_.parseNotes(legsNotes);
            migrated = true;
        }
        if (migrated && dbOpened) {
            store_.saveDatabase();
        }
    }

    page_ = std::make_unique<ItemsPage>();
    page_->setStore(&store_);
    page_->setOnTodosChanged([this] { store_.saveDatabase(); });
    page_->setOnNotesChanged([this] {
        store_.saveDatabase();
        refreshStickyCards();
    });
    page_->setOnStickyRequested([this](std::uint32_t noteId) { syncStickyCard(noteId); });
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
    for (const core::NoteItem& note : store_.notes()) {
        if (note.sticky && note.deletedAt == 0) {
            syncStickyCard(note.id);
        }
    }
    reminderTimer_.start(5000, [this] { checkReminders(); });
    pollToastActivation();
    return true;
}

void NotesHost::checkReminders()
{
    pollToastActivation();
    const std::vector<core::DueReminder> due = store_.dueReminders();
    if (due.empty()) {
        return;
    }
    if (dndActive(store_)) {
        bool any = false;
        for (const core::DueReminder& reminder : due) {
            any = store_.markReminderNotified(reminder) || any;
        }
        if (any) {
            store_.saveDatabase();
        }
        return;
    }
    const bool soundOn = store_.setting(L"notify_sound", L"1") != L"0";
    int shown = 0;
    bool changed = false;
    for (const core::DueReminder& reminder : due) {
        if (shown >= 3) {
            break;
        }
        if (!store_.markReminderNotified(reminder)) {
            continue;
        }
        changed = true;
        ++shown;
        const core::DueReminder captured = reminder;
        const std::wstring title = (captured.note ? L"便签提醒 · " : L"待办提醒 · ") + captured.title;
        std::wstring body = captured.subtitle;
        if (!captured.timeText.empty()) {
            body += (body.empty() ? L"" : L" · ") + captured.timeText;
        }
        const wchar_t* kind = captured.note ? L"note" : L"todo";
        const std::wstring idText = std::to_wstring(captured.id);
        const std::wstring basePath = std::wstring(kind) + L"/" + idText;
        std::vector<infra::ToastAction> actions;
        if (captured.note) {
            actions.push_back(infra::ToastAction{ L"知道了", L"dismiss/" + basePath });
        } else {
            actions.push_back(infra::ToastAction{ L"完成", L"complete/" + basePath });
        }
        actions.push_back(infra::ToastAction{ L"10分钟后", L"snooze/" + basePath + L"/10" });
        actions.push_back(infra::ToastAction{ L"1小时后", L"snooze/" + basePath + L"/60" });
        store_.addNotificationHistory(title, body);
        const bool systemShown = infra::WindowsToast::show(L"QYa.Notes", L"青芽便签待办", title, body, L"qya-notes",
                                                           L"open/" + basePath, actions, !soundOn);
        if (!systemShown) {
            infra::ReminderToast::show(title, captured.subtitle, captured.timeText, [this, captured](int minutes) {
                if (store_.snoozeReminder(captured.note, captured.id, minutes)) {
                    store_.saveDatabase();
                    if (page_ != nullptr) {
                        page_->refreshAll();
                    }
                }
            }, [this, captured] {
                if (window_) {
                    window_->show();
                }
                if (page_ != nullptr) {
                    if (captured.note) {
                        page_->openNoteById(captured.id);
                    } else {
                        page_->openTodoById(captured.id);
                    }
                }
            });
        }
    }
    if (changed) {
        store_.saveDatabase();
    }
}

void NotesHost::pollToastActivation()
{
    const std::wstring uri =
        infra::takeToastActivation(infra::toastPendingPath(L"qingya_notes_toast.txt"));
    infra::ToastActivation activation;
    if (!infra::parseToastActivation(uri, activation)) {
        return;
    }
    if (activation.action == L"open") {
        if (window_) {
            window_->show();
        }
        if (page_ != nullptr) {
            if (activation.kind == L"note") {
                page_->openNoteById(activation.id);
            } else {
                page_->openTodoById(activation.id);
            }
        }
        return;
    }
    if (activation.action == L"complete" && activation.kind == L"todo") {
        core::TodoItem* todo = store_.findTodo(activation.id);
        if (todo != nullptr && !todo->done && todo->deletedAt == 0) {
            store_.toggleTodoDone(activation.id);
            store_.saveDatabase();
            if (page_ != nullptr) {
                page_->refreshAll();
            }
        }
        return;
    }
    if (activation.action == L"snooze") {
        if (store_.snoozeReminder(activation.kind == L"note", activation.id, activation.minutes)) {
            store_.saveDatabase();
            if (page_ != nullptr) {
                page_->refreshAll();
            }
        }
        return;
    }
    if (activation.action == L"dismiss" && activation.kind == L"note") {
        core::NoteItem* note = store_.findNote(activation.id);
        if (note != nullptr) {
            note->reminderDate = 0;
            note->reminder.clear();
            note->remindedFor.clear();
            store_.saveDatabase();
            if (page_ != nullptr) {
                page_->refreshAll();
            }
        }
    }
}

NotesHost::StickyCard* NotesHost::findStickyCard(std::uint32_t noteId)
{
    for (auto& card : stickyCards_) {
        if (card != nullptr && card->noteId == noteId) {
            return card.get();
        }
    }
    return nullptr;
}

void NotesHost::refreshStickyCards()
{
    for (auto& card : stickyCards_) {
        if (card != nullptr && card->page != nullptr) {
            card->page->refresh();
            if (card->window != nullptr) {
                core::NoteItem* note = store_.findNote(card->noteId);
                applyStickyBackdrop(card->window.get(), note != nullptr ? note->color : 0);
            }
        }
    }
}

void NotesHost::syncStickyCard(std::uint32_t noteId)
{
    core::NoteItem* note = store_.findNote(noteId);
    StickyCard* existing = findStickyCard(noteId);
    if (note == nullptr || !note->sticky || note->deletedAt != 0) {
        if (existing != nullptr) {
            closeStickyCard(noteId, false);
        }
        return;
    }
    if (note->stickySleep) {
        if (existing != nullptr) {
            existing->page->refresh();
            existing->window->hide();
        }
        return;
    }
    const float height = note->stickyCollapsed ? NoteCardPage::kCollapsedHeight : NoteCardPage::kHeight;
    if (existing != nullptr) {
        existing->page->refresh();
        applyStickyBackdrop(existing->window.get(), note->color);
        existing->window->resize(NoteCardPage::kWidth, height);
        existing->page->relayout();
        existing->window->show();
        return;
    }

    auto card = std::make_unique<StickyCard>();
    card->noteId = noteId;
    card->page = std::make_unique<NoteCardPage>();
    card->page->setStore(&store_, noteId);
    card->page->setOnChanged([this] {
        store_.saveDatabase();
        if (page_ != nullptr) {
            page_->refreshAll();
        }
    });
    card->page->setOnCollapsedChanged([this, noteId](bool collapsed) {
        if (core::NoteItem* current = store_.findNote(noteId)) {
            current->stickyCollapsed = collapsed;
            store_.saveDatabase();
        }
        if (StickyCard* current = findStickyCard(noteId)) {
            current->window->resize(NoteCardPage::kWidth,
                                    collapsed ? NoteCardPage::kCollapsedHeight : NoteCardPage::kHeight);
            current->page->relayout();
        }
    });
    card->page->setOnClose([this, noteId] {
        stickyCloseTimer_.start(1, [this, noteId] { closeStickyCard(noteId, true); });
    });
    card->page->setOnSleepRequested([this, noteId] {
        if (core::NoteItem* current = store_.findNote(noteId)) {
            current->stickySleep = true;
            store_.saveDatabase();
        }
        if (StickyCard* current = findStickyCard(noteId)) {
            current->window->hide();
        }
        if (page_ != nullptr) {
            page_->refreshAll();
        }
    });

    ui::platform::WindowDesc desc;
    desc.width = NoteCardPage::kWidth;
    desc.height = height;
    desc.margin = 0.0f;
    desc.topMost = true;
    desc.toolWindow = true;
    desc.draggable = true;
    desc.snapToWorkArea = true;
    desc.snapThreshold = 20.0f;
    desc.quitOnDestroy = false;
    desc.title = L"桌面便签";
    card->window = std::make_unique<ui::ext::GlassWindowHost>(desc);
    card->window->usePageGlass(true);
    applyStickyBackdrop(card->window.get(), note->color);
    card->window->setRoot(card->page.get());
    if (!card->window->create()) {
        return;
    }
    card->page->setCollapsed(note->stickyCollapsed);
    card->page->relayout();
    card->window->setOnMoved([this, noteId](ui::Point pos) {
        if (core::NoteItem* current = store_.findNote(noteId)) {
            current->stickyX = static_cast<int>(std::lround(pos.x));
            current->stickyY = static_cast<int>(std::lround(pos.y));
            store_.saveDatabase();
        }
    });
    card->window->setOnClosed([this, noteId] {
        stickyCloseTimer_.start(1, [this, noteId] { closeStickyCard(noteId, true); });
    });

    int x = note->stickyX;
    int y = note->stickyY;
    if (x != 0 || y != 0) {
        const float savedScale = card->window->dpiScale();
        const float savedHeight = note->stickyCollapsed ? NoteCardPage::kCollapsedHeight : NoteCardPage::kHeight;
        RECT cardRect{ x, y, x + static_cast<int>(NoteCardPage::kWidth * savedScale),
                       y + static_cast<int>(savedHeight * savedScale) };
        if (MonitorFromRect(&cardRect, MONITOR_DEFAULTTONULL) == nullptr) {
            x = 0;
            y = 0;
        }
    }
    if (x == 0 && y == 0) {
        RECT workArea{};
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);
        const float scale = card->window->dpiScale();
        const int index = static_cast<int>(stickyCards_.size());
        const int cascade = (index % 4) * 26;
        x = workArea.right - static_cast<int>((NoteCardPage::kWidth + 12.0f) * scale) - cascade;
        y = workArea.bottom - static_cast<int>((NoteCardPage::kHeight + 96.0f) * scale) - cascade;
        if (x < workArea.left) x = workArea.left;
        if (y < workArea.top) y = workArea.top;
    }
    card->window->moveTo(static_cast<float>(x), static_cast<float>(y));
    card->window->show();
    stickyCards_.push_back(std::move(card));
    if (page_ != nullptr) {
        page_->refreshAll();
    }
}

void NotesHost::closeStickyCard(std::uint32_t noteId, bool clearStickyFlag)
{
    for (auto it = stickyCards_.begin(); it != stickyCards_.end(); ++it) {
        if (*it != nullptr && (*it)->noteId == noteId) {
            stickyCards_.erase(it);
            break;
        }
    }
    if (clearStickyFlag) {
        if (core::NoteItem* note = store_.findNote(noteId)) {
            if (note->sticky || note->stickySleep) {
                note->sticky = false;
                note->stickySleep = false;
                store_.saveDatabase();
            }
        }
    }
    if (page_ != nullptr) {
        page_->refreshAll();
    }
}

void NotesHost::shutdown()
{
    reminderTimer_.stop();
    stickyCloseTimer_.stop();
    stickyCards_.clear();
    window_.reset();
    page_.reset();
}

} // namespace app