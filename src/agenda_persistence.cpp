#include "agenda_internal.hpp"
#include "initiative_agenda.hpp"
#include "persistence_internal.hpp"
#include "timeline_internal.hpp"
#include <ranges>
#include <stdexcept>

namespace corerpg::detail {
namespace {
template<class Sink>
struct Writer {
    Sink& bytes;

    void put(std::uint64_t value, unsigned width = 8) noexcept(noexcept(bytes.push_back(0))) {
        for (unsigned i = 0; i < width; ++i) {
            bytes.push_back(static_cast<std::uint8_t>(value & 0xFFU));
            value >>= 8U;
        }
    }

    void sequence(const auto& range) noexcept(noexcept(bytes.push_back(0))) {
        for (const auto value : range) bytes.push_back(static_cast<std::uint8_t>(value));
    }

    void integer(std::int64_t value) { put(ordered_value(value)); }
    void anchor(const TemporalAnchor& anchor) {
        const auto& row = anchor.definition;
        const auto& rule = row.rule;
        put(row.identity.owner.value()); put(row.identity.subsystem, 4);
        put(anchor.tick); integer(row.value); integer(rule.rate); integer(rule.minimum); integer(rule.maximum);
        put(rule.version, 1); put(rule.enabled, 1); put(rule.threshold_count, 1); put(anchor.sides, 1);
        for (const auto value : rule.thresholds) integer(value);
        for (const auto key : row.dependencies) put(key);
        put(anchor.generation); put(anchor.cause);
    }

    void transfer(const AgendaTransfer& transfer) {
        sequence(transfer.campaign);
        put(transfer.principal); put(transfer.authority); put(transfer.provenance); put(transfer.action_kind);
        put(transfer.expected_revision.value_or(0));
        put(transfer.source.value()); put(transfer.target.value()); put(transfer.read_dependency.value());
        put(transfer.magnitude);
        put(transfer.expected_revision.has_value(), 1);
        put(transfer.debit.size(), 1); put(transfer.credit.size(), 1);
        sequence(transfer.debit);
        sequence(transfer.credit);
    }

    void request(const AgendaRequest& request) {
        if (i6::demography_cut(request)) throw std::invalid_argument("private demography cut has no historical codec");
        put(request.key.id);
        put(request.key.due);
        put(request.actor.value());
        put(static_cast<unsigned>(request.key.priority), 1);
        const auto* typed = std::get_if<AgendaTransfer>(&request.payload);
        const auto* control = std::get_if<AgendaControl>(&request.payload);
        const auto* change = std::get_if<AgendaTemporalChange>(&request.payload);
        const auto* crossing = std::get_if<AgendaTemporalCrossing>(&request.payload);
        const auto* commitment = std::get_if<AgendaCommitmentStep>(&request.payload);
        const auto* wake = std::get_if<AgendaDecisionWake>(&request.payload);
        const auto* org = std::get_if<organization::Payload>(&request.payload);
        const auto* logistics = std::get_if<logistics::Payload>(&request.payload);
        const auto* initiative = i6::extension(request);
        const bool adaptation = initiative && std::holds_alternative<i7::Link>(initiative->act);
        put(initiative && std::holds_alternative<i7::Bond>(initiative->act) ? 12 :
            initiative && std::holds_alternative<i7::Fact>(initiative->act) ? 13 :
            adaptation ? i7::wire_tag : initiative ? i6::wire_tag : logistics ? 9 : org ? 8 : wake ? 7 : commitment ? 6 : crossing ? 5 : change ? 4 : control ? 3 : typed ? 2 : 1, 1);
        put(request.causes.size(), 1);
        put(request.lifecycle.has_value(), 1);
        if (typed) {
            transfer(*typed);
        } else if (control) {
            put(static_cast<unsigned>(control->kind), 1);
            put(control->target); put(control->checkpoint);
            put(control->principal); put(control->authority); put(control->provenance);
        } else if (change) {
            put(change->identity.owner.value()); put(change->identity.subsystem, 4); put(change->dependency);
            integer(change->rate); integer(change->minimum); integer(change->maximum);
            for (const auto key : change->dependencies) put(key);
            put(change->replace_dependencies, 1);
            put(change->principal); put(change->authority); put(change->provenance);
        } else if (crossing) {
            put(crossing->slot, 4); put(crossing->subsystem, 4); put(crossing->generation);
            integer(crossing->threshold); integer(crossing->value); put(crossing->rising, 1);
        } else if (commitment) {
            const auto& op = commitment->operation;
            put(static_cast<unsigned>(op.operation), 1);
            put(op.commitment); put(op.reservation); put(op.required_reservation);
            put(op.participant.value()); put(op.resource.value());
            put(op.window.begin); put(op.window.end); put(op.quantity);
            put(op.cursor, 4); put(op.generation, 4);
            put(op.principal); put(op.authority); put(op.provenance);
            put(commitment->batch() ? 2 : commitment->effect() ? 1 : 0, 1);
            if (commitment->effect()) transfer(*commitment->effect());
            if (const auto* batch = commitment->batch()) {
                put(batch->recipe); put(batch->version, 4);
                put(static_cast<unsigned>(batch->operation), 1);
                put(batch->trial.measurement.is_valid(), 1);
                put(batch->movements.size(), 1);
                if (batch->trial.measurement.is_valid()) {
                    put(batch->trial.measurement.value());
                    put(batch->trial.unfavorable_below); put(batch->trial.favorable_from);
                }
                for (const auto& movement : batch->movements) {
                    put(movement.stock.value()); put(movement.quantity); put(movement.reservation);
                    put(static_cast<unsigned>(movement.when), 1);
                }
            }
        } else if (initiative) {
            put(initiative->bytes.size(), 4);
            sequence(initiative->bytes);
        } else if (logistics) {
            const auto &act = logistics->act();
            put(static_cast<unsigned>(act.operation), 1);
            put(act.scope.value()); put(act.peer.value()); put(act.account.value());
            put(act.root); put(act.previous); put(act.prerequisite);
            put(act.expires); put(act.quantity); put(act.terms);
            put(act.priority, 4);
            put(act.lines.size(), 1); put(act.route.size(), 1);
            for (const auto &line : act.lines) {
                put(line.source.value()); put(line.destination.value()); put(line.cargo.value());
                put(line.quantity); put(line.consideration, 1); put(line.asset.value());
            }
            for (const auto &leg : act.route) {
                put(leg.from.value()); put(leg.to.value()); put(leg.duration);
            }
        } else if (org) {
            const auto &act = org->act();
            put(static_cast<unsigned>(act.operation), 1);
            put(act.scope.value()); put(act.subject.value()); put(act.target.value());
            put(act.basis); put(act.grant); put(act.value);
            put(act.window.begin); put(act.window.end);
        } else if (wake) {
            put(static_cast<unsigned>(wake->trigger), 4);
            put(wake->requested_action, 4);
            put(0); put(0); put(0);
        } else {
            for (const auto word : timed_operation(std::get<ActionOperation>(request.payload))) put(word);
        }
        for (const auto& cause : request.causes) {
            put(cause.id);
            put(static_cast<unsigned>(cause.kind), 1);
        }
        if (request.lifecycle) {
            const auto& lifecycle = *request.lifecycle;
            put((lifecycle.expires_at ? 1U : 0U) | (lifecycle.attempt ? 2U : 0U), 1);
            put(lifecycle.expires_at.value_or(0));
            put(lifecycle.attempt ? lifecycle.attempt->predecessor : 0);
            put(lifecycle.attempt ? lifecycle.attempt->generation : 0, 4);
            put(lifecycle.attempt ? lifecycle.attempt->root : 0);
            put(lifecycle.recipients.size(), 1);
            put(0, 1);
            for (const auto recipient : lifecycle.recipients) put(recipient.value());
        }
    }
    void receipt(const AgendaReceipt& r, bool evolved) {
        put(static_cast<unsigned>(r.state), 1);
        put(static_cast<unsigned>(r.rejection), 1);
        put(static_cast<unsigned>(r.typed_status), 1);
        put(r.roll.has_value(), 1);
        put(r.revision_before); put(r.revision_after); put(r.roll.value_or(0));
        if (evolved) put(r.intervention);
    }
};

struct Reader {
    std::span<const std::uint8_t> bytes;
    std::uint64_t get(unsigned width = 8) noexcept {
        std::uint64_t result = 0;
        for (unsigned i = 0; i < width; ++i) result |= std::uint64_t{bytes[i]} << (8 * i);
        bytes = bytes.subspan(width);
        return result;
    }
    std::int64_t integer() noexcept { return signed_value(get()); }
    bool anchor(TemporalAnchor& anchor) noexcept {
        if (bytes.size() < temporal_anchor_bytes) return false;
        auto& row = anchor.definition;
        auto& rule = row.rule;
        row.identity.owner = EntityId{get()}; row.identity.subsystem = static_cast<std::uint32_t>(get(4));
        anchor.tick = get(); row.value = integer(); rule.rate = integer();
        rule.minimum = integer(); rule.maximum = integer();
        rule.version = static_cast<std::uint8_t>(get(1));
        const auto enabled = get(1);
        if (enabled > 1) return false;
        rule.enabled = enabled != 0;
        rule.threshold_count = static_cast<std::uint8_t>(get(1));
        anchor.sides = static_cast<std::uint8_t>(get(1));
        for (auto& value : rule.thresholds) value = integer();
        for (auto& key : row.dependencies) key = get();
        anchor.generation = get(); anchor.cause = get();
        return enrollment_valid(row, UINT64_MAX);
    }

    bool transfer(AgendaTransfer& t) {
        if (bytes.size() < transfer_header) return false;
        for (auto& byte : t.campaign) byte = static_cast<std::uint8_t>(get(1));
        t.principal = get(); t.authority = get(); t.provenance = get(); t.action_kind = get();
        const auto expected = get();
        t.source = EntityId{get()}; t.target = EntityId{get()}; t.read_dependency = EntityId{get()};
        t.magnitude = get();
        const auto has_expected = get(1), debit = get(1), credit = get(1);
        if (has_expected > 1 || (!has_expected && expected) || debit > max_property_key ||
            credit > max_property_key || bytes.size() < debit + credit) return false;
        if (has_expected) t.expected_revision = expected;
        t.debit.assign(reinterpret_cast<const char*>(bytes.data()), static_cast<std::size_t>(debit));
        bytes = bytes.subspan(static_cast<std::size_t>(debit));
        t.credit.assign(reinterpret_cast<const char*>(bytes.data()), static_cast<std::size_t>(credit));
        bytes = bytes.subspan(static_cast<std::size_t>(credit));
        return true;
    }

    bool request(AgendaRequest& r, bool evolved, bool temporal, bool commitments, bool autonomy, bool organizations,
                 bool production_enabled, bool logistics_enabled, bool initiative_enabled, bool adaptation, std::uint64_t remaining_bond, bool independent_vital) {
        if (bytes.size() < request_header) return false;
        r.key.id = get(); r.key.due = get(); r.actor = EntityId{get()};
        r.key.priority = static_cast<AgendaClass>(get(1));
        const auto tag = get(1), causes = get(1);
        const auto lifecycle = get(1);
        if (lifecycle > (evolved ? 1U : 0U) || causes > max_causes) return false;
        if (tag == 1) {
            if (bytes.size() < legacy_payload) return false;
            const auto operation = get(), a = get(), b = get(), c = get();
            if (!read_timed_operation(r.payload.emplace<ActionOperation>(), operation, a, b, c))
                return false;
        } else if (tag == 2) {
            if (!transfer(r.payload.emplace<AgendaTransfer>())) return false;
        } else if (tag == 3 && evolved) {
            if (bytes.size() < control_payload) return false;
            const auto kind = static_cast<AgendaControlKind>(get(1));
            const auto target = get(), checkpoint = get();
            const auto principal = get(), authority = get(), provenance = get();
            r.payload.emplace<AgendaControl>(kind, target, checkpoint, principal, authority, provenance);
        } else if (tag == 4 && temporal) {
            if (bytes.size() < temporal_change_bytes) return false;
            auto& change = r.payload.emplace<AgendaTemporalChange>();
            change.identity.owner = EntityId{get()};
            change.identity.subsystem = static_cast<std::uint32_t>(get(4));
            change.dependency = get();
            change.rate = integer(); change.minimum = integer(); change.maximum = integer();
            for (auto& key : change.dependencies) key = get();
            const auto replace = get(1);
            if (replace > 1) return false;
            change.replace_dependencies = replace != 0;
            change.principal = get(); change.authority = get(); change.provenance = get();
        } else if (tag == 5 && temporal) {
            if (bytes.size() < temporal_crossing_bytes) return false;
            auto& crossing = r.payload.emplace<AgendaTemporalCrossing>();
            crossing.slot = static_cast<std::uint32_t>(get(4));
            crossing.subsystem = static_cast<std::uint32_t>(get(4));
            crossing.generation = get();
            crossing.threshold = integer(); crossing.value = integer();
            const auto rising = get(1);
            if (rising > 1) return false;
            crossing.rising = rising != 0;
        } else if (tag == 6 && commitments) {
            if (bytes.size() < commitment_payload) return false;
            auto& step = r.payload.emplace<AgendaCommitmentStep>();
            auto& op = step.operation;
            op.operation = static_cast<CommitmentOperation>(get(1));
            op.commitment = get(); op.reservation = get(); op.required_reservation = get();
            op.participant = EntityId{get()}; op.resource = EntityId{get()};
            op.window.begin = get(); op.window.end = get(); op.quantity = get();
            op.cursor = static_cast<std::uint32_t>(get(4));
            op.generation = static_cast<std::uint32_t>(get(4));
            op.principal = get(); op.authority = get(); op.provenance = get();
            const auto effect = get(1);
            if (effect > (production_enabled ? 2U : 1U)) return false;
            if (effect == 1) {
                AgendaTransfer decoded;
                if (!transfer(decoded)) return false;
                step.set_effect(decoded);
            }
            if (effect == 2) {
                if (bytes.size() < batch_header) return false;
                production::Batch batch{0, 0, std::vector<production::Movement>(0)};
                batch.recipe = get();
                batch.version = static_cast<std::uint32_t>(get(4));
                batch.operation = static_cast<production::Operation>(get(1));
                const auto experimental = get(1), count = get(1);
                if (experimental > 1 || (experimental && bytes.size() < trial_bytes)) return false;
                if (experimental) {
                    batch.trial.measurement = EntityId{get()};
                    if (!batch.trial.measurement.is_valid()) return false;
                    batch.trial.unfavorable_below = get();
                    batch.trial.favorable_from = get();
                }
                if (!count || count > production::max_movements || count > bytes.size() / movement_bytes)
                    return false;
                batch.movements.reserve(static_cast<std::size_t>(count));
                for (std::size_t i = 0; i < count; ++i) {
                    const EntityId stock{get()};
                    const auto quantity = get(), reservation = get();
                    batch.movements.push_back({stock, quantity, reservation, static_cast<production::Outcome>(get(1))});
                }
                step.set_batch(batch_source(batch));
            }
        } else if (remaining_bond && ((initiative_enabled && (tag == 12 || tag == 13)) || (independent_vital && tag == 13))) {
            if (lifecycle || causes > 3 || (tag == 13 && causes) || bytes.size() < 4) return false;
            const auto length = get(4);
            const auto overhead = 36 + 9 * causes;
            if (length > remaining_bond || length > bytes.size() || overhead > bytes.size()-length ||
                32 + overhead > remaining_bond-length ||
                !i7::decode_bond(r,static_cast<unsigned>(tag),bytes.first(length))) return false;
            bytes = bytes.subspan(length);
        } else if (tag == i7::wire_tag && adaptation && initiative_enabled) {
            if (lifecycle || !causes || causes > 4 || bytes.size() < 4 + i7::body_size ||
                get(4) != i7::body_size) return false;
            const auto body = bytes.first(i7::body_size);
            const auto link = i7::decode(body);
            if (!link || r.key.priority != i7::priority(*link)) return false;
            r.payload = i6::PayloadAccess::make(*link, body);
            bytes = bytes.subspan(i7::body_size);
        } else if (tag == i6::wire_tag && initiative_enabled) {
            if (lifecycle || causes > i6::max_evidence || bytes.size() < 4) return false;
            const auto length = get(4);
            if (!length || length > i6::max_body_bytes || length > bytes.size()) return false;
            const auto body = bytes.first(static_cast<std::size_t>(length));
            auto act = i6::decode(body);
            if (!act || r.key.priority != i6::priority(*act)) return false;
            r.payload = i6::PayloadAccess::make(std::move(*act), body);
            bytes = bytes.subspan(body.size());
        } else if (tag == 9 && logistics_enabled) {
            if (bytes.size() < logistics_payload) return false;
            auto act = i6::empty_logistics_act();
            act.operation = static_cast<logistics::Operation>(get(1));
            act.scope = EntityId{get()}; act.peer = EntityId{get()}; act.account = EntityId{get()};
            act.root = get(); act.previous = get(); act.prerequisite = get();
            act.expires = get(); act.quantity = get(); act.terms = get();
            act.priority = static_cast<std::uint32_t>(get(4));
            const auto lines = get(1), legs = get(1);
            if (lines > logistics::max_lines || legs > logistics::max_route ||
                lines * logistics_line_bytes + legs * logistics_leg_bytes > bytes.size()) return false;
            act.lines.reserve(lines);
            for (std::uint64_t i = 0; i < lines; ++i) {
                logistics::Line line{EntityId{get()}, EntityId{get()}, EntityId{get()}, get()};
                const auto consideration = get(1);
                if (consideration > 1) return false;
                line.consideration = consideration != 0;
                line.asset = EntityId{get()};
                act.lines.push_back(line);
            }
            act.route.reserve(legs);
            for (std::uint64_t i = 0; i < legs; ++i)
                act.route.push_back({EntityId{get()}, EntityId{get()}, get()});
            r.payload = i6::PayloadAccess::copy_logistics(act);
        } else if (tag == 8 && organizations) {
            if (bytes.size() < organization_payload) return false;
            const auto kind = static_cast<organization::Operation>(get(1));
            const EntityId scope{get()}, subject{get()}, target{get()};
            const auto basis = get(), grant = get(), value = get();
            const auto begin = get(), end = get();
            r.payload.emplace<organization::Payload>(
                organization::Act{kind, scope, subject, target, basis, grant, value, {begin, end}});
        } else if (tag == 7 && autonomy) {
            if (bytes.size() < legacy_payload) return false;
            const auto trigger = get(4), action = get(4);
            if (trigger < 1 || trigger > static_cast<unsigned>(DecisionTrigger::boundary) ||
                get() || get() || get()) return false;
            r.payload.emplace<AgendaDecisionWake>(static_cast<DecisionTrigger>(trigger),
                                                   static_cast<std::uint32_t>(action));
        } else return false;
        if (causes > bytes.size() / 9) return false;
        r.causes.reserve(static_cast<std::size_t>(causes));
        for (std::uint64_t i = 0; i < causes; ++i) {
            const auto id = get();
            const auto kind = static_cast<CauseKind>(get(1));
            r.causes.push_back({id, kind});
        }
        if (lifecycle) {
            if (bytes.size() < lifecycle_header) return false;
            const auto flags = get(1), expires = get(), predecessor = get(), generation = get(4);
            const auto root = get(), count = get(1);
            if (get(1) || flags > 3 || (!(flags & 1) && expires) ||
                (!(flags & 2) && (predecessor || generation || root)) ||
                count > max_recipients || count > bytes.size() / 8) return false;
            auto& data = r.lifecycle.emplace();
            if (flags & 1) data.expires_at = expires;
            if (flags & 2) data.attempt = AgendaAttempt{predecessor, static_cast<std::uint32_t>(generation), root};
            data.recipients.reserve(static_cast<std::size_t>(count));
            for (std::uint64_t i = 0; i < count; ++i) data.recipients.emplace_back(get());
        }
        return true;
    }
    bool receipt(AgendaReceipt& r, bool evolved) noexcept {
        if (bytes.size() < agenda_receipt_size(evolved)) return false;
        r.state = static_cast<TimedState>(get(1));
        r.rejection = static_cast<ActionRejection>(get(1));
        r.typed_status = static_cast<typed::StateStatus>(get(1));
        const auto flag = get(1);
        r.revision_before = get(); r.revision_after = get();
        const auto roll = get();
        if (flag > 1 || (!flag && roll)) return false;
        if (flag) r.roll = roll;
        if (evolved) r.intervention = get();
        return true;
    }
};
} // namespace

void append_agenda_header(std::vector<std::uint8_t>& bytes, const TimelineSnapshot& s,
                          std::size_t core_size, std::size_t pending, std::size_t terminal, bool initiative, bool adaptation) {
    Writer writer{bytes}; // Caller has already written the magic.
    const bool evolved = s.evolution.has_value();
    const bool temporal = s.temporal_version != 0;
    writer.put(s.independent_vital ? i7::vital_version : adaptation ? i7::time_version : initiative ? i6::time_version : s.logistics ? 16 : s.production ? 15 : s.organizations ? 12 + s.organizations : s.agenda->storage == ArchiveStorage::autonomy ? 12 :
               s.commitments ? 7 : temporal ? 6 : evolved ? 5 : 4, 4);
    writer.put(s.continuation ? 3 : 1, 4);
    writer.put(temporal ? 3 : evolved ? 2 : 1, 4); // order policy
    writer.put(1, 4); // tick policy
    writer.put(core_size); writer.put(s.now);
    writer.put(pending); writer.put(terminal);
    writer.put(pending + terminal);
    const auto frontier = s.frontier.value_or(AgendaKey{0, static_cast<AgendaClass>(0), 0});
    writer.put(frontier.due); writer.put(frontier.id); writer.put(static_cast<unsigned>(frontier.priority));
    writer.put(s.continuation ? s.continuation->horizon : 0);
    const auto& config = *s.agenda;
    writer.put(config.entry_bytes); writer.put(config.reserved_streams); writer.put(config.max_pending);
    const auto& limits = config.limits;
    writer.put(limits.max_bytes); writer.put(limits.max_links); writer.put(limits.max_streams);
    writer.put(limits.max_definitions); writer.put(limits.max_relations); writer.put(limits.max_populations);
    writer.put(limits.max_memberships); writer.put(limits.max_definition_bytes); writer.put(limits.max_knowledge);
    if (evolved) {
        writer.put(s.evolution->inherited_terminals);
        writer.put(s.evolution->propagation.event);
        writer.put(s.evolution->propagation.recipient);
    }
    if (temporal) {
        writer.put(s.temporal_version, 4);
        writer.put(s.anchors.size(), 4);
    }
}

void append_identity(std::vector<std::uint8_t>& bytes,const AgendaRecord& record,bool pending) {
    Writer writer{bytes};
    writer.request(record.request);
    if (!pending) writer.receipt(record.receipt,true);
}

static void write_agenda_tail(auto& writer, const TimelineSnapshot& s,
                              const AgendaRecordMap* pending, const AgendaRecordMap* terminal) {
    const bool evolved = s.evolution.has_value();
    for (const auto& anchor : s.anchors) writer.anchor(anchor);
    const auto write_records = [&](const auto& records, bool completed) {
        for (const auto& record : records) {
            writer.request(record.request);
            if (completed) writer.receipt(record.receipt, evolved);
        }
    };
    if (pending && terminal) {
        write_records(std::views::values(*pending), false);
        write_records(std::views::values(*terminal), true);
    } else {
        write_records(s.pending, false);
        write_records(s.terminal, true);
    }
}

void append_agenda_tail(std::vector<std::uint8_t>& bytes, const TimelineSnapshot& s,
                        const AgendaRecordMap* pending, const AgendaRecordMap* terminal) {
    Writer writer{bytes};
    write_agenda_tail(writer, s, pending, terminal);
    writer.put(save_checksum(bytes), 4);
}

bool matches_agenda_tail(std::span<const std::uint8_t> expected, const TimelineSnapshot& s,
                         const AgendaRecordMap* pending, const AgendaRecordMap* terminal) {
    struct Comparison {
        std::span<const std::uint8_t> input;
        bool equal = true;
        void push_back(std::uint8_t byte) noexcept {
            if (input.empty() || input.front() != byte) equal = false;
            else input = input.subspan(1);
        }
    } comparison{expected};
    Writer writer{comparison};
    write_agenda_tail(writer, s, pending, terminal);
    return comparison.equal && comparison.input.empty();
}

AgendaDecode read_agenda(std::span<const std::uint8_t> bytes, TimelineSnapshot& s,
                         std::span<const std::uint8_t>& core, bool evolved, bool temporal, bool commitments,
                         ArchiveStorage storage, PersistenceLimits caller, std::uint8_t organizations, bool production_enabled,
                         bool logistics_enabled,
                         AgendaRecordMap* pending_nodes, AgendaRecordMap* terminal_nodes, bool initiative) {
    s.independent_vital = bytes.size() > 8 && bytes[8] == i7::vital_version;
    s.production = production_enabled;
    s.logistics = logistics_enabled;
    s.organizations = organizations;
    s.commitments = commitments;
    if (bytes.size() < archive_overhead(evolved, temporal)) return AgendaDecode::size;
    Reader reader{bytes.subspan(12, bytes.size() - 16)};
    const auto flags = reader.get(4), order = reader.get(4), tick = reader.get(4);
    if ((flags != 1 && flags != 3) || order != (temporal ? 3U : evolved ? 2U : 1U) || tick != 1) return AgendaDecode::version;
    const auto core_size = reader.get();
    s.now = reader.get();
    const auto pending = reader.get(), terminal = reader.get(), last_id = reader.get();
    const auto due = reader.get(), id = reader.get(), priority = reader.get(), horizon = reader.get();
    if (id) {
        if (priority > (storage == ArchiveStorage::autonomy ? 5U : temporal ? 4U : 2U) || (!evolved && !priority)) return AgendaDecode::invalid;
        s.frontier = AgendaKey{due, static_cast<AgendaClass>(priority), id};
    } else if (due || priority) return AgendaDecode::invalid;
    if (flags == 1 && horizon) return AgendaDecode::invalid;
    auto& config = s.agenda.emplace();
    config.storage = storage;
    config.entry_bytes = reader.get(); config.reserved_streams = reader.get();
    const auto max_pending = reader.get();
    if (max_pending > UINT32_MAX) return AgendaDecode::limit;
    config.max_pending = static_cast<std::uint32_t>(max_pending);
    auto& limits = config.limits;
    limits.max_bytes = reader.get(); limits.max_links = reader.get(); limits.max_streams = reader.get();
    limits.max_definitions = reader.get(); limits.max_relations = reader.get(); limits.max_populations = reader.get();
    limits.max_memberships = reader.get(); limits.max_definition_bytes = reader.get(); limits.max_knowledge = reader.get();
    if (evolved) {
        auto& evolution = s.evolution.emplace();
        evolution.inherited_terminals = reader.get();
        evolution.propagation.event = reader.get();
        evolution.propagation.recipient = reader.get();
        if (evolution.inherited_terminals > terminal ||
            evolution.propagation.event > terminal - evolution.inherited_terminals ||
            evolution.propagation.recipient >= max_recipients) return AgendaDecode::invalid;
    }
    std::uint64_t anchors{};
    if (temporal) {
        s.temporal_version = static_cast<std::uint32_t>(reader.get(4));
        if (s.temporal_version != 1) return AgendaDecode::version;
        anchors = reader.get(4);
        if (anchors > AgendaConfig::max_pending_entries || anchors > config.entry_bytes / temporal_anchor_bytes)
            return AgendaDecode::limit;
    }
    if (!config_valid(config) || !within_limits(limits, caller) || bytes.size() > limits.max_bytes) return AgendaDecode::limit;
    if (core_size > reader.bytes.size()) return AgendaDecode::size;
    core = reader.bytes.first(static_cast<std::size_t>(core_size));
    reader.bytes = reader.bytes.subspan(static_cast<std::size_t>(core_size));
    if (reader.bytes.size() > config.entry_bytes) return AgendaDecode::limit;
    if (anchors > reader.bytes.size() / temporal_anchor_bytes) return AgendaDecode::size;
    if (s.development_frozen.size() > anchors || s.development_charge > config.entry_bytes ||
        anchors > (config.entry_bytes-s.development_charge)/temporal_anchor_bytes) return AgendaDecode::limit;
    std::optional<AgendaKey> next;
    s.anchors.reserve(static_cast<std::size_t>(anchors));
    for (std::uint32_t slot = 0; slot < anchors; ++slot) {
        auto& anchor = s.anchors.emplace_back();
        if (!reader.anchor(anchor)) return AgendaDecode::invalid;
        if (slot < s.development_frozen.size() && s.development_frozen[slot]) continue;
        const auto wake = plan(anchor, slot).key;
        if (wake && (!next || *wake < *next)) next = wake;
    }
    const auto min_record = (initiative || s.independent_vital) ? i6::min_record_bytes : min_request;
    const auto receipt_size = agenda_receipt_size(evolved);
    const auto max_records = config.entry_bytes / (min_record + receipt_size);
    if (pending > config.max_pending || pending > max_records || terminal > max_records - pending ||
        last_id != pending + terminal || reader.bytes.size() > config.entry_bytes) return AgendaDecode::limit;
    if (pending > reader.bytes.size() / min_record ||
        terminal > (reader.bytes.size() - pending * min_record) / (min_record + receipt_size))
        return AgendaDecode::size;
    if (!pending_nodes) s.pending.reserve(static_cast<std::size_t>(pending));
    if (!terminal_nodes) s.terminal.reserve(static_cast<std::size_t>(terminal));
    std::uint64_t charged = s.development_charge + anchors * temporal_anchor_bytes;
    for (const bool is_terminal : {false, true}) {
        auto& records = is_terminal ? s.terminal : s.pending;
        auto* nodes = is_terminal ? terminal_nodes : pending_nodes;
        const auto count = is_terminal ? terminal : pending;
        std::uint64_t previous = 0;
        for (std::uint64_t i = 0; i < count; ++i) {
            AgendaRecord* record;
            if (nodes) {
                if (reader.bytes.size() < request_header) return AgendaDecode::invalid;
                auto header = reader;
                const auto id = header.get();
                if (id <= previous || id > last_id) return AgendaDecode::invalid;
                record = &nodes->try_emplace(nodes->end(), id)->second;
                previous = id;
            } else {
                record = &records.emplace_back();
            }
            if (!reader.request(record->request, evolved, temporal, commitments,
                                storage == ArchiveStorage::autonomy, organizations, production_enabled, logistics_enabled, initiative,
                                bytes[8] >= i7::time_version,
                                is_terminal && (bytes[8] == i7::bond_version || s.independent_vital) ? config.entry_bytes-charged : 0, s.independent_vital) ||
                (is_terminal && !reader.receipt(record->receipt, evolved))) return AgendaDecode::invalid;
            const auto charge = request_size(record->request) + receipt_size;
            if (charge > config.entry_bytes - charged) return AgendaDecode::limit;
            charged += charge;
            if (!is_terminal && (!next || record->request.key < *next)) next = record->request.key;
        }
    }
    if (flags == 3) {
        if (!next) return AgendaDecode::invalid;
        s.continuation = AgendaContinuation{horizon, *next};
    }
    return reader.bytes.empty() ? AgendaDecode::ok : AgendaDecode::size;
}
} // namespace corerpg::detail

namespace corerpg {
std::uint64_t AgendaRecord::fingerprint() const noexcept {
    struct Hash {
        std::uint64_t value{14695981039346656037ULL};
        void push_back(std::uint8_t byte) noexcept {
            value ^= byte;
            value *= 1099511628211ULL;
        }
    } hash;
    detail::Writer writer{hash};
    writer.request(request);
    return hash.value;
}
} // namespace corerpg
