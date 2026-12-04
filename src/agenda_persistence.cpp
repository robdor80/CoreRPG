#include "agenda_internal.hpp"
#include "persistence_internal.hpp"
#include "timeline_internal.hpp"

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

    void request(const AgendaRequest& request) {
        put(request.key.id);
        put(request.key.due);
        put(request.actor.value());
        put(static_cast<unsigned>(request.key.priority), 1);
        const auto* typed = std::get_if<AgendaTransfer>(&request.payload);
        put(typed ? 2 : 1, 1);
        put(request.causes.size(), 1);
        put(0, 1);
        if (typed) {
            sequence(typed->campaign);
            put(typed->principal); put(typed->authority); put(typed->provenance); put(typed->action_kind);
            put(typed->expected_revision.value_or(0));
            put(typed->source.value()); put(typed->target.value()); put(typed->read_dependency.value());
            put(typed->magnitude);
            put(typed->expected_revision.has_value(), 1);
            put(typed->debit.size(), 1); put(typed->credit.size(), 1);
            sequence(typed->debit);
            sequence(typed->credit);
        } else {
            for (const auto word : timed_operation(std::get<ActionOperation>(request.payload))) put(word);
        }
        for (const auto& cause : request.causes) {
            put(cause.id);
            put(static_cast<unsigned>(cause.kind), 1);
        }
    }
    void receipt(const AgendaReceipt& r) {
        put(static_cast<unsigned>(r.state), 1);
        put(static_cast<unsigned>(r.rejection), 1);
        put(static_cast<unsigned>(r.typed_status), 1);
        put(r.roll.has_value(), 1);
        put(r.revision_before); put(r.revision_after); put(r.roll.value_or(0));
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
    bool request(AgendaRequest& r) {
        if (bytes.size() < request_header) return false;
        r.key.id = get(); r.key.due = get(); r.actor = EntityId{get()};
        r.key.priority = static_cast<AgendaClass>(get(1));
        const auto tag = get(1), causes = get(1);
        if (get(1) || causes > max_causes) return false;
        if (tag == 1) {
            if (bytes.size() < legacy_payload) return false;
            const auto operation = get(), a = get(), b = get(), c = get();
            if (!read_timed_operation(r.payload.emplace<ActionOperation>(), operation, a, b, c))
                return false;
        } else if (tag == 2) {
            if (bytes.size() < transfer_header) return false;
            auto& t = r.payload.emplace<AgendaTransfer>();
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
        } else return false;
        if (causes > bytes.size() / 9) return false;
        r.causes.reserve(static_cast<std::size_t>(causes));
        for (std::uint64_t i = 0; i < causes; ++i) {
            const auto id = get();
            const auto kind = static_cast<CauseKind>(get(1));
            r.causes.push_back({id, kind});
        }
        return true;
    }
    bool receipt(AgendaReceipt& r) noexcept {
        if (bytes.size() < receipt_bytes) return false;
        r.state = static_cast<TimedState>(get(1));
        r.rejection = static_cast<ActionRejection>(get(1));
        r.typed_status = static_cast<typed::StateStatus>(get(1));
        const auto flag = get(1);
        r.revision_before = get(); r.revision_after = get();
        const auto roll = get();
        if (flag > 1 || (!flag && roll)) return false;
        if (flag) r.roll = roll;
        return true;
    }
};
} // namespace

void append_agenda(std::vector<std::uint8_t>& bytes, const TimelineSnapshot& s,
                   std::span<const std::uint8_t> core) {
    Writer writer{bytes}; // Caller has already written the magic.
    writer.put(4, 4);
    writer.put(s.continuation ? 3 : 1, 4);
    writer.put(1, 4); // order policy
    writer.put(1, 4); // tick policy
    writer.put(core.size()); writer.put(s.now);
    writer.put(s.pending.size()); writer.put(s.terminal.size());
    writer.put(s.pending.size() + s.terminal.size());
    const auto frontier = s.frontier.value_or(AgendaKey{0, static_cast<AgendaClass>(0), 0});
    writer.put(frontier.due); writer.put(frontier.id); writer.put(static_cast<unsigned>(frontier.priority));
    writer.put(s.continuation ? s.continuation->horizon : 0);
    const auto& config = *s.agenda;
    writer.put(config.entry_bytes); writer.put(config.reserved_streams); writer.put(config.max_pending);
    const auto& limits = config.limits;
    writer.put(limits.max_bytes); writer.put(limits.max_links); writer.put(limits.max_streams);
    writer.put(limits.max_definitions); writer.put(limits.max_relations); writer.put(limits.max_populations);
    writer.put(limits.max_memberships); writer.put(limits.max_definition_bytes); writer.put(limits.max_knowledge);
    bytes.insert(bytes.end(), core.begin(), core.end());
    for (const auto& record : s.pending) writer.request(record.request);
    for (const auto& record : s.terminal) {
        writer.request(record.request);
        writer.receipt(record.receipt);
    }
    writer.put(save_checksum(bytes), 4);
}

AgendaDecode read_agenda(std::span<const std::uint8_t> bytes, TimelineSnapshot& s,
                         std::span<const std::uint8_t>& core) {
    if (bytes.size() < agenda_overhead) return AgendaDecode::size;
    Reader reader{bytes.subspan(12, bytes.size() - 16)};
    const auto flags = reader.get(4), order = reader.get(4), tick = reader.get(4);
    if ((flags != 1 && flags != 3) || order != 1 || tick != 1) return AgendaDecode::version;
    const auto core_size = reader.get();
    s.now = reader.get();
    const auto pending = reader.get(), terminal = reader.get(), last_id = reader.get();
    const auto due = reader.get(), id = reader.get(), priority = reader.get(), horizon = reader.get();
    if (id) {
        if (priority != 1 && priority != 2) return AgendaDecode::invalid;
        s.frontier = AgendaKey{due, static_cast<AgendaClass>(priority), id};
    } else if (due || priority) return AgendaDecode::invalid;
    if (flags == 1 && horizon) return AgendaDecode::invalid;
    auto& config = s.agenda.emplace();
    config.entry_bytes = reader.get(); config.reserved_streams = reader.get();
    const auto max_pending = reader.get();
    if (max_pending > UINT32_MAX) return AgendaDecode::limit;
    config.max_pending = static_cast<std::uint32_t>(max_pending);
    auto& limits = config.limits;
    limits.max_bytes = reader.get(); limits.max_links = reader.get(); limits.max_streams = reader.get();
    limits.max_definitions = reader.get(); limits.max_relations = reader.get(); limits.max_populations = reader.get();
    limits.max_memberships = reader.get(); limits.max_definition_bytes = reader.get(); limits.max_knowledge = reader.get();
    if (!config_valid(config) || bytes.size() > limits.max_bytes) return AgendaDecode::limit;
    if (core_size > reader.bytes.size()) return AgendaDecode::size;
    core = reader.bytes.first(static_cast<std::size_t>(core_size));
    reader.bytes = reader.bytes.subspan(static_cast<std::size_t>(core_size));
    const auto max_records = config.entry_bytes / (min_request + receipt_bytes);
    if (pending > config.max_pending || pending > max_records || terminal > max_records - pending ||
        last_id != pending + terminal || reader.bytes.size() > config.entry_bytes) return AgendaDecode::limit;
    if (pending > reader.bytes.size() / min_request ||
        terminal > (reader.bytes.size() - pending * min_request) / (min_request + receipt_bytes))
        return AgendaDecode::size;
    s.pending.reserve(static_cast<std::size_t>(pending));
    s.terminal.reserve(static_cast<std::size_t>(terminal));
    std::optional<AgendaKey> next;
    std::uint64_t charged = 0;
    for (const bool is_terminal : {false, true}) {
        auto& records = is_terminal ? s.terminal : s.pending;
        const auto count = is_terminal ? terminal : pending;
        for (std::uint64_t i = 0; i < count; ++i) {
            auto& record = records.emplace_back();
            if (!reader.request(record.request) || (is_terminal && !reader.receipt(record.receipt)))
                return AgendaDecode::invalid;
            const auto charge = request_size(record.request) + receipt_bytes;
            if (charge > config.entry_bytes - charged) return AgendaDecode::limit;
            charged += charge;
            if (!is_terminal && (!next || record.request.key < *next)) next = record.request.key;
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
