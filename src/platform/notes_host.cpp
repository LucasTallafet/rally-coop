#include "platform/notes_host.h"

#include "sim/reference_speed.h"

#include <utility>

namespace rally::platform {

namespace {

// «…-notas.csv» pasa a «…-notas-bot.csv»; si no acaba así, se añade «-bot» antes de la extensión.
std::string bot_log_name(const std::string& path) {
    const std::string suffix = "-notas.csv";
    if (path.size() >= suffix.size() &&
        path.compare(path.size() - suffix.size(), suffix.size(), suffix) == 0) {
        return path.substr(0, path.size() - suffix.size()) + "-notas-bot.csv";
    }
    const std::size_t dot = path.find_last_of('.');
    return dot == std::string::npos ? path + "-bot"
                                    : path.substr(0, dot) + "-bot" + path.substr(dot);
}

} // namespace

void NotesSession::start_stage(double stage_length, std::vector<game::DirectionChange> changes,
                               std::string stage_name, std::string log_path) {
    close();
    queue_.reset(stage_length);
    changes_ = std::move(changes);
    stage_name_ = std::move(stage_name);
    log_path_ = std::move(log_path);
    bot_log_path_ = bot_log_name(log_path_);
    stage_ = true;
    // Mundo nuevo: el bot del anterior se tira; attach_bot crea el de este tramo.
    bot_.reset();
    mirror_item_ = 0;
    mirror_order_ = 0;
    bot_was_active_ = false;
    discarding_ = false;
    mailbox_count_ = 0;
}

void NotesSession::start_without_stage() {
    close();
    queue_.reset(0.0);
    changes_.clear();
    bot_.reset();
    mirror_item_ = 0;
    mirror_order_ = 0;
    bot_was_active_ = false;
    discarding_ = false;
    mailbox_count_ = 0;
    stage_ = false;
}

void NotesSession::attach_bot(const sim::StageAxis& axis) {
    bot_.emplace(axis, changes_, sim::ReferenceSpeedProfile::build(axis));
}

void NotesSession::open_log() {
    std::string error;
    if (!log_.open(log_path_, io::notes_log_header(stage_name_), error)) {
        error_ = "registro de notas: " + error;
    }
}

void NotesSession::apply_person_order(const game::NoteOrder& order, std::uint64_t step,
                                      double car_s) {
    const game::NoteApplied result = queue_.apply(order, car_s);
    if (!log_.is_open() && error_.empty()) {
        open_log();
    }
    if (log_.is_open()) {
        log_.append(step, car_s, order, result, changes_);
    }
}

void NotesSession::apply_bot_order(const game::NoteOrder& order, std::uint64_t step, double car_s) {
    const game::NoteApplied result = queue_.apply(order, car_s);
    if (!bot_log_.is_open() && error_.empty()) {
        std::string error;
        if (!bot_log_.open(bot_log_path_, io::notes_log_header(stage_name_), error)) {
            error_ = "registro de notas del bot: " + error;
        }
    }
    if (bot_log_.is_open()) {
        bot_log_.append(step, car_s, order, result, changes_);
    }
    if (trace_ != nullptr) {
        trace_->push_back({step, car_s, order});
    }
}

void NotesSession::bot_step(std::uint64_t step, double car_s, double speed) {
    if (!bot_.has_value()) {
        return;
    }
    game::NoteOrder order;
    if (!bot_->update(step, car_s, speed, order)) {
        return;
    }
    // El espejo avanza como el índice del bot, se use la orden o no.
    const game::BotItem& item = bot_->plan()[mirror_item_];
    if (++mirror_order_ >= item.count) {
        ++mirror_item_;
        mirror_order_ = 0;
    }
    const bool at_boundary = mirror_order_ == 0;
    if (!(bot_active() && bot_was_active_)) {
        return; // apagado, con copiloto o sin resolver todavía: la salida se tira
    }
    if (discarding_) {
        discarding_ = !at_boundary; // lo que queda de la nota a medias no se canta
        return;
    }
    if (mailbox_count_ == kMailboxSize) {
        // No ocurre (una orden por fotograma como mucho); si pasara, cae la más vieja.
        mailbox_[0] = mailbox_[1];
        --mailbox_count_;
    }
    mailbox_[mailbox_count_++] = {order, step, car_s};
}

void NotesSession::clear_for_bot(std::uint64_t step, double car_s) {
    if (queue_.size() > 0) {
        apply_bot_order(game::clear_all_order(), step, car_s);
    }
}

// Cambios de estado del bot. Con `before_orders`: antes de aplicar las órdenes del copiloto de
// este fotograma (aquí se ve si llega uno); después: el bot pasa a activo o a inactivo.
void NotesSession::resolve_bot_state(bool copilot_now, std::uint64_t step, double car_s,
                                     bool before_orders) {
    if (before_orders) {
        if (copilot_now && !copilot_present_) {
            // Llega un copiloto: las notas del bot no se mezclan con las suyas.
            if (bot_active() && bot_was_active_) {
                clear_for_bot(step, car_s);
            }
            mailbox_count_ = 0;
            bot_was_active_ = false;
        }
        copilot_present_ = copilot_now;
        return;
    }
    if (bot_active()) {
        if (!bot_was_active_) {
            // Pasa a activo (tecla o se va el copiloto): cola vacía y sin el resto de la nota que
            // el bot tuviera a medias.
            clear_for_bot(step, car_s);
            mailbox_count_ = 0;
            discarding_ = mirror_order_ > 0;
            bot_was_active_ = true;
        }
    } else {
        bot_was_active_ = false;
        mailbox_count_ = 0;
    }
}

int NotesSession::deliver_mailbox() {
    int applied = 0;
    for (std::size_t i = 0; i < mailbox_count_; ++i) {
        apply_bot_order(mailbox_[i].order, mailbox_[i].step, mailbox_[i].s);
        ++applied;
    }
    mailbox_count_ = 0;
    return applied;
}

int NotesSession::flush_bot(std::uint64_t step, double car_s) {
    if (!stage_) {
        return 0;
    }
    resolve_bot_state(copilot_present_, step, car_s, false);
    return deliver_mailbox();
}

int NotesSession::pump(net::Host& host, std::uint64_t step, double car_s) {
    int applied = 0;
    if (stage_) {
        resolve_bot_state(host.copilot_connected(), step, car_s, true);
    }
    game::NoteOrder order;
    while (host.take_note_order(order)) {
        if (!stage_) {
            continue;
        }
        apply_person_order(order, step, car_s);
        ++applied;
    }
    if (stage_) {
        resolve_bot_state(copilot_present_, step, car_s, false);
        deliver_mailbox();
    }
    host.publish_notes(queue_);
    return applied;
}

std::string NotesSession::take_error() { return std::exchange(error_, std::string()); }

void NotesSession::close() {
    std::string error;
    if (log_.is_open() && !log_.close(error)) {
        error_ = "registro de notas: " + error;
    }
    if (bot_log_.is_open() && !bot_log_.close(error)) {
        error_ = "registro de notas del bot: " + error;
    }
}

} // namespace rally::platform
