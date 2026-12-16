#include "game/notes.h"

#include "sim/rmath.h"

#include <algorithm>
#include <cstddef>

namespace rally::game {

namespace {

bool finite(double v) { return (v - v) == 0.0; } // falso con NaN e infinitos

} // namespace

NoteDistance counter_distance(int metres) {
    NoteDistance d;
    d.kind = DistanceKind::Metres;
    d.source = DistanceSource::Counter;
    d.metres = static_cast<std::uint16_t>(
        metres < 0 ? 0 : (metres > kMaxNoteDistanceM ? kMaxNoteDistanceM : metres));
    return d;
}

NoteOrder corner_order(double s, NoteGrade grade, NoteSide side) {
    NoteOrder o;
    o.kind = NoteOrderKind::Corner;
    o.s = s;
    o.grade = grade;
    o.side = side;
    return o;
}

NoteOrder hazard_order(double s, NoteMark hazard) {
    NoteOrder o;
    o.kind = NoteOrderKind::Hazard;
    o.s = s;
    o.mark = hazard;
    return o;
}

NoteOrder mark_order(NoteMark mark) {
    NoteOrder o;
    o.kind = NoteOrderKind::Mark;
    o.mark = mark;
    return o;
}

NoteOrder distance_order(const NoteDistance& distance) {
    NoteOrder o;
    o.kind = NoteOrderKind::Distance;
    o.distance = distance;
    return o;
}

NoteOrder erase_last_order() {
    NoteOrder o;
    o.kind = NoteOrderKind::EraseLast;
    return o;
}

NoteOrder clear_all_order() {
    NoteOrder o;
    o.kind = NoteOrderKind::ClearAll;
    return o;
}

NoteOrder correct_order(double s, NoteGrade grade, NoteSide side) {
    NoteOrder o;
    o.kind = NoteOrderKind::CorrectNote;
    o.s = s;
    o.grade = grade;
    o.side = side;
    return o;
}

NoteOrder erase_this_order(double s) {
    NoteOrder o;
    o.kind = NoteOrderKind::EraseThis;
    o.s = s;
    return o;
}

std::int32_t anchor_mm(double s) {
    const double r = rmath::floor(s * 1000.0 + 0.5);
    return static_cast<std::int32_t>(rmath::clamp(r, -2147483648.0, 2147483647.0));
}

bool valid(const NoteDistance& d) {
    if (static_cast<unsigned>(d.kind) > static_cast<unsigned>(DistanceKind::Metres) ||
        static_cast<unsigned>(d.source) > static_cast<unsigned>(DistanceSource::Counter)) {
        return false;
    }
    if ((d.kind == DistanceKind::None) != (d.source == DistanceSource::None)) {
        return false;
    }
    if (d.kind != DistanceKind::Metres) {
        return d.metres == 0;
    }
    return d.metres <= kMaxNoteDistanceM && d.metres % 10 == 0;
}

bool valid(const NoteOrder& o) {
    switch (o.kind) {
    case NoteOrderKind::Corner:
    case NoteOrderKind::CorrectNote:
        return finite(o.s) && static_cast<unsigned>(o.grade) >= 1 &&
               static_cast<unsigned>(o.grade) <= static_cast<unsigned>(NoteGrade::Hairpin) &&
               (o.side == NoteSide::Left || o.side == NoteSide::Right);
    case NoteOrderKind::Hazard:
        return finite(o.s) && static_cast<unsigned>(o.mark) < kNoteMarkCount && is_hazard(o.mark);
    case NoteOrderKind::Mark:
        return static_cast<unsigned>(o.mark) < kNoteMarkCount;
    case NoteOrderKind::Distance:
        return valid(o.distance);
    case NoteOrderKind::EraseLast:
    case NoteOrderKind::ClearAll:
        return true;
    case NoteOrderKind::EraseThis:
        return finite(o.s);
    }
    return false;
}

void NoteQueue::reset(double stage_length) {
    count_ = 0;
    length_ = finite(stage_length) && stage_length > 0.0 ? stage_length : 0.0;
    next_id_ = 1;
    revision_ = 0;
    erased_total_ = 0;
    last_result_ = NoteResult::Applied;
}

void NoteQueue::push_erased(const Note& note) {
    erased_[erased_total_ % kMaxNotes] = note;
    ++erased_total_;
}

NoteApplied NoteQueue::apply(const NoteOrder& order, double car_s) {
    ++revision_;
    NoteApplied out;
    if (!valid(order)) {
        out.result = NoteResult::Invalid;
        last_result_ = out.result;
        return out;
    }
    switch (order.kind) {
    case NoteOrderKind::Corner:
    case NoteOrderKind::Hazard: {
        if (count_ >= kMaxNotes) {
            // Cola llena: se va la que llegó primero (la posición 0), sin reservas.
            push_erased(notes_[0]);
            std::copy(notes_.begin() + 1, notes_.begin() + count_, notes_.begin());
            --count_;
            out.erased = 1;
        }
        Note n;
        n.id = next_id_++;
        n.s = order.s < 0.0 ? 0.0 : (order.s > length_ ? length_ : order.s);
        if (order.kind == NoteOrderKind::Corner) {
            n.grade = order.grade;
            n.side = order.side;
        } else {
            n.marks = mark_bit(order.mark);
        }
        notes_[static_cast<std::size_t>(count_++)] = n;
        out.has_note = true;
        out.note = n;
        break;
    }
    case NoteOrderKind::Mark:
    case NoteOrderKind::Distance: {
        if (count_ == 0) {
            out.result = NoteResult::NoNote;
            break;
        }
        Note& n = notes_[static_cast<std::size_t>(count_ - 1)];
        out.has_note = true;
        out.note = n;
        if (n.s < car_s) {
            out.result = NoteResult::Passed; // la misma regla que «corregir»: no cambia nada
            break;
        }
        if (order.kind == NoteOrderKind::Mark) {
            n.marks = static_cast<std::uint16_t>(n.marks | mark_bit(order.mark));
        } else {
            n.distance = order.distance;
        }
        out.note = n;
        break;
    }
    case NoteOrderKind::EraseLast: {
        if (count_ == 0) {
            out.result = NoteResult::NoNote;
            break;
        }
        out.has_note = true;
        out.note = notes_[static_cast<std::size_t>(--count_)];
        push_erased(out.note);
        out.erased = 1;
        break;
    }
    case NoteOrderKind::CorrectNote:
    case NoteOrderKind::EraseThis: {
        // La última llegada con ese ancla en mm.
        const std::int32_t want = anchor_mm(order.s);
        int found = -1;
        for (int i = count_ - 1; i >= 0; --i) {
            if (anchor_mm(notes_[static_cast<std::size_t>(i)].s) == want) {
                found = i;
                break;
            }
        }
        if (found < 0) {
            out.result = NoteResult::NoNote;
            break;
        }
        const Note old = notes_[static_cast<std::size_t>(found)];
        if (order.kind == NoteOrderKind::CorrectNote) {
            out.has_old = true;
            out.old_note = old;
            if (old.s < car_s) {
                out.result = NoteResult::Passed;
                break;
            }
            std::copy(notes_.begin() + found + 1, notes_.begin() + count_, notes_.begin() + found);
            Note n;
            n.id = next_id_++;
            n.s = old.s;
            n.grade = order.grade;
            n.side = order.side;
            notes_[static_cast<std::size_t>(count_ - 1)] = n;
            out.has_note = true;
            out.note = n;
        } else {
            std::copy(notes_.begin() + found + 1, notes_.begin() + count_, notes_.begin() + found);
            --count_;
            push_erased(old);
            out.has_note = true;
            out.note = old;
            out.erased = 1;
        }
        break;
    }
    case NoteOrderKind::ClearAll: {
        if (count_ == 0) {
            out.result = NoteResult::NoNote;
            break;
        }
        for (int i = 0; i < count_; ++i) {
            push_erased(notes_[static_cast<std::size_t>(i)]);
        }
        out.erased = count_;
        count_ = 0;
        break;
    }
    }
    last_result_ = out.result;
    return out;
}

NotesView NoteQueue::view(double car_s) const {
    NotesView v;
    for (int i = 0; i < count_; ++i) {
        const Note& n = notes_[static_cast<std::size_t>(i)];
        if (n.s < car_s) {
            continue; // pasada: una comparación, no un campo
        }
        ++v.ahead;
        if (!v.has_next || n.s < v.next.s) {
            v.after = v.next;
            v.has_after = v.has_next;
            v.next = n;
            v.has_next = true;
        } else if (!v.has_after || n.s < v.after.s) {
            v.after = n;
            v.has_after = true;
        }
    }
    return v;
}

std::string distance_text(const NoteDistance& d) {
    if (d.kind == DistanceKind::None) {
        return {};
    }
    return d.metres == 0 ? "y" : std::to_string(d.metres);
}

std::string note_call_text(const Note& n) {
    struct MarkText {
        NoteMark mark;
        const char* text;
    };
    // Orden fijo, no el del bit: modificadores, luego peligros.
    static constexpr MarkText kMarkText[] = {
        {NoteMark::Tightens, "se cierra"},
        {NoteMark::Opens, "se abre"},
        {NoteMark::Long, "larga"},
        {NoteMark::Crest, "cresta"},
        {NoteMark::Jump, "salto"},
        {NoteMark::Caution, "cuidado"},
        {NoteMark::DontCut, "no cortes"},
        {NoteMark::Bumps, "baches"},
        {NoteMark::Rocks, "piedras"},
        {NoteMark::Narrows, "se estrecha"},
        {NoteMark::AdverseCamber, "contraperalte"},
    };
    std::string out;
    auto add = [&out](const std::string& part) {
        if (!out.empty()) {
            out += ' ';
        }
        out += part;
    };
    if (n.grade == NoteGrade::Hairpin) {
        add("H");
    } else if (n.grade != NoteGrade::None) {
        add(std::to_string(static_cast<unsigned>(n.grade)));
    }
    if (n.side == NoteSide::Left) {
        add("izquierda");
    } else if (n.side == NoteSide::Right) {
        add("derecha");
    }
    for (const MarkText& m : kMarkText) {
        if ((n.marks & mark_bit(m.mark)) != 0) {
            add(m.text);
        }
    }
    return out;
}

std::string note_text(const Note& n) {
    std::string out = note_call_text(n);
    const std::string d = distance_text(n.distance);
    if (!d.empty()) {
        if (!out.empty()) {
            out += ' ';
        }
        out += d;
    }
    return out;
}

bool real_distance_after(const std::vector<DirectionChange>& changes, double anchor_s,
                         double& metres) {
    if (changes.empty()) {
        return false;
    }
    std::size_t best = 0;
    double best_dist = 0.0;
    for (std::size_t i = 0; i < changes.size(); ++i) {
        const DirectionChange& c = changes[i];
        const double dist = anchor_s < c.s_start ? c.s_start - anchor_s
                                                 : (anchor_s > c.s_end ? anchor_s - c.s_end : 0.0);
        // A igual distancia gana el de s_start mayor (los cambios van ordenados por s_start).
        if (i == 0 || dist <= best_dist) {
            best = i;
            best_dist = dist;
        }
    }
    if (best + 1 >= changes.size()) {
        return false;
    }
    metres = changes[best + 1].s_start - changes[best].s_end;
    return true;
}

} // namespace rally::game
