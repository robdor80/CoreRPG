#include "psychology_internal.hpp"
#include <corerpg/history.hpp>
#include <tuple>

namespace corerpg::psych {
using namespace memory;
namespace detail {
Shelf Block::shelf(const AgendaRequest &r, EntityId owner) const noexcept {
    const auto &m = policy->memory_rules;
    return {owner, m && r.key.id > memories.activation ? m->partition(r, owner) : Access{}};
}
const Journal *Memory::find(Shelf s) const noexcept {
    const auto *j = journals.get(s);
    return j ? j->get() : nullptr;
}
unsigned Memory::waiting(Shelf s) const noexcept {
    const auto *n = reserved.get(s);
    return n ? *n : 0;
}
bool Memory::reserve(Shelf s) {
    if (s.second == Access{})
        return true;
    const auto *j = find(s);
    const auto n = waiting(s);
    if (s.second > Access::restricted || n + (j ? j->size() : 0) >= depth)
        return false;
    reserved.put(s, n + 1);
    ++pending;
    return true;
}
void Memory::record(Shelf s, std::shared_ptr<const Journal> next) {
    if (s.second == Access{})
        return;
    const auto n = waiting(s);
    require(n && pending);
    --pending;
    if (n == 1)
        reserved.erase(s);
    else
        reserved.put(s, n - 1);
    if (!next)
        return;
    const auto &last = next->back();
    const auto *previous = find(s);
    if (!previous) {
        bool first = true;
        for (unsigned i = 1; i <= static_cast<unsigned>(Access::restricted); ++i)
            first &= !find({s.first, static_cast<Access>(i)});
        owners += first;
    }
    if (std::ranges::none_of(std::span{*next}.first(next->size() - 1),
                             [&](const Episode &e) { return e.fact.claim == last.fact.claim; }))
        ++beliefs;
    roots += last.root == Pair{last.event, s.first};
    ++count;
    if (previous != next.get())
        journals.put(s, next);
}
namespace {
const Episode *lookup(const Journal *j, U event) {
    if (!j)
        return nullptr;
    auto it = std::ranges::find(*j, event, &Episode::event);
    return it == j->end() ? nullptr : &*it;
}
bool evidence(Role role) { return role == Role::support || role == Role::oppose; }

// One vote per proved origin. Repeating a report cannot even raise the
// confidence of the first observation. Unresolved provenance gets no vote.
Belief review(const Journal &journal, const Claim &claim, Grade threshold) {
    std::array<Pair, depth> seen{};
    unsigned count = 0, yes = 0, no = 0;
    Grade positive = 0, negative = 0;
    bool possible = false, certified = false;
    for (const auto &e : journal) {
        const auto &o = e.fact;
        if (o.claim != claim || e.withdrawn)
            continue;
        possible |= o.role == Role::tentative || evidence(o.role);
        if (!evidence(o.role) || !e.root.first)
            continue;
        if (std::find(seen.begin(), seen.begin() + count, e.root) != seen.begin() + count)
            continue;
        seen[count++] = e.root;
        if (o.role == Role::support) {
            ++yes;
            positive = std::max(positive, o.confidence);
            certified |= o.channel == Channel::certified;
        } else {
            ++no;
            negative = std::max(negative, o.confidence);
        }
    }
    if (yes && no)
        return {Stance::doubts, std::min(positive, negative)};
    if (certified)
        return {Stance::accredited, positive};
    if (yes >= threshold)
        return {Stance::believes, positive};
    if (no >= threshold)
        return {Stance::rejects, negative};
    return {possible ? Stance::possible : Stance::unresolved, std::max(positive, negative)};
}
Grade access_at(const Episode &e, Tick now) {
    if (e.consolidated || !e.fact.decay)
        return e.strength;
    const auto elapsed = now - e.anchor;
    if (elapsed > e.strength / static_cast<U>(e.fact.decay))
        return 0;
    return static_cast<Grade>(e.strength - elapsed * e.fact.decay);
}
} // namespace

std::shared_ptr<const Journal> Memory::prepare(Shelf s, U id, Tick tick, const Observation &o,
                                               const State &state, const Rules &rules, bool replay) const {
    const auto &c = o.claim;
    if (!o.kind || !c.subject || !c.predicate || !c.scope || (c.end && c.begin >= c.end) ||
        c.meaning < Meaning::number || c.meaning > Meaning::unknown ||
        (c.meaning >= Meaning::absent && c.value) || o.observed > tick ||
        (o.occurred && *o.occurred > o.observed) || (o.valid_until && o.valid_until <= o.observed) ||
        o.channel < Channel::participation || o.channel > Channel::certified || o.role < Role::support ||
        o.role > Role::consolidate || (o.channel == Channel::reasoning && o.role != Role::tentative) ||
        (c.meaning == Meaning::unknown && evidence(o.role)))
        return {};
    // A reference to a not-yet-admitted person is a broken registry
    // dependency. Never record a rejection that could replay as success
    // after that ID was issued.
    require((!o.participant.is_valid() || state.entity(o.participant)) &&
            (!o.source.is_valid() || state.entity(o.source)));
    Episode entry{o, id, tick, tick, {}, {}, o.relevance};
    const auto *old = find(s);
    // Only the fresh, unpublished replay tree can append in place. Its
    // journals were allocated mutable here and have never been captured.
    // Live receipts always copy one bounded journal, even if uniquely held.
    std::shared_ptr<Journal> next;
    if (replay && old) {
        const auto &slot = *journals.get(s);
        require(slot.use_count() == 1);
        next = std::const_pointer_cast<Journal>(slot);
    } else {
        next = std::make_shared<Journal>(0);
        next->reserve((old ? old->size() : 0) + 1);
        if (old)
            next->insert(next->end(), old->begin(), old->end());
    }
    if (o.role >= Role::retract) {
        auto target = std::ranges::find(*next, o.reference, &Episode::event);
        if (target == next->end() || target->fact.claim != c || target->withdrawn ||
            target->fact.role >= Role::retract)
            return {};
        if (o.role == Role::retract) {
            // Withdraw the same evidence even when its transmission was repeated.
            for (auto &e : *next)
                if (&e == &*target || (target->root.first && e.root == target->root && e.fact.claim == c))
                    e.withdrawn = true;
        } else {
            target->strength = std::max(access_at(*target, tick), o.relevance);
            target->anchor = tick;
            target->consolidated |= o.role == Role::consolidate;
        }
    } else if (o.channel == Channel::testimony || o.channel == Channel::rumor) {
        if (o.reference) {
            const auto *parent = lookup(find({o.source, s.second}), o.reference);
            if (!parent || parent->event == id || parent->learned > o.observed || parent->withdrawn ||
                parent->anchor > o.observed || !access_at(*parent, o.observed) || parent->fact.claim != c ||
                parent->fact.role != o.role || (o.occurred && o.occurred != parent->fact.occurred))
                return {};
            entry.root = parent->root;
            for (const auto &e : *next)
                if (e.withdrawn && e.root.first && e.root == entry.root && e.fact.claim == c)
                    entry.withdrawn = true;
        }
    } else {
        if (o.reference || (o.channel == Channel::certified && !o.source.is_valid()))
            return {};
        if (evidence(o.role))
            entry.root = {id, s.first};
    }
    // A replay builds many journals concurrently. Bound unused capacity after
    // the first few entries while keeping geometric growth for deep histories.
    if (replay && next->size() == next->capacity() && next->size() >= 4)
        next->reserve(std::min<std::size_t>(depth, next->size() + std::max<std::size_t>(2, next->size() / 4)));
    next->push_back(entry);
    next->back().then = review(*next, c, rules.corroboration);
    return next;
}

bool Memory::same(const Memory &m) const noexcept {
    if (activation != m.activation || count != m.count)
        return false;
    bool equal = true;
    journals.each([&](Shelf s, const auto &j) {
        const auto *other = m.find(s);
        equal &= other && *other == *j;
    });
    return equal;
}
namespace {
void claim_bytes(Bytes &out, const Claim &c) {
    put(out, c.subject, 8);
    put(out, c.predicate, 2);
    put(out, c.scope, 2);
    put(out, static_cast<U>(c.meaning), 1);
    put(out, static_cast<U>(c.value), 4);
    put(out, c.begin, 8);
    put(out, c.end, 8);
}
void belief_bytes(Bytes &out, Belief b) {
    put(out, static_cast<U>(b.stance), 1);
    put(out, b.confidence, 1);
}
} // namespace
void Memory::encode(Bytes &out, View *comparison) const {
    journals.each([&](Shelf s, const auto &j) {
        for (const auto &e : *j) {
            const auto &o = e.fact;
            put(out, s.first.value(), 8);
            put(out, e.event, 8);
            put(out, static_cast<U>(s.second), 1);
            claim_bytes(out, o.claim);
            put(out, o.source.value(), 8);
            put(out, o.participant.value(), 8);
            put(out, o.reference, 8);
            put(out, o.occurred.value_or(0), 8);
            put(out, o.observed, 8);
            put(out, o.valid_until, 8);
            put(out, o.kind, 2);
            put(out, static_cast<U>(o.interpretation), 2);
            put(out, static_cast<U>(o.channel), 1);
            put(out, static_cast<U>(o.role), 1);
            put(out, o.relevance, 1);
            put(out, o.precision, 1);
            put(out, o.confidence, 1);
            put(out, o.decay, 1);
            put(out, o.occurred.has_value(), 1);
            belief_bytes(out, e.then);
        }
        verify_block_chunk(out, comparison);
    });
}
Decision Root::personal(const Block &b, const AgendaRecord &event, EntityId owner, bool replay,
                      bool must_apply) const {
    auto decision = personality(b, event, owner, replay);
    const auto s = b.shelf(event.request, owner);
    if (s.second == Access{} ||
        (decision.outcome != Outcome::applied && decision.outcome != Outcome::unchanged))
        return decision;
    auto *origin = state().origins ? state().origins->find(owner) : nullptr;
    const auto &rules = *b.policy->memory_rules;
    std::optional<Observation> proposal;
    require(rules.observe({event, owner, b.row(owner), origin ? &origin->key : nullptr,
                           origin ? origin->recipe->version() : 0, rng.master_seed()},
                          proposal));
    if (!proposal)
        return decision;
    const auto &key = event.request.key;
    if (decision.edits >= 62)
        return {Outcome::rejected, {}, decision.edits};
    ++decision.edits;
    // A later rejection must leave the previous journal intact. On replay
    // only an expected application can append in place, because disagreement
    // then aborts the entire candidate in Root::rebuild.
    decision.journal =
        b.memories.prepare(s, key.id, key.due, *proposal, state(), rules, replay && must_apply);
    if (!decision.journal || !b.prepare_social(decision, event.request, owner))
        return {Outcome::rejected, {}, decision.edits};
    decision.outcome = Outcome::applied;
    return decision;
}
} // namespace detail
} // namespace corerpg::psych

namespace corerpg::psych {
namespace detail {
bool audience_allowed(Use use, Access access, bool self) {
    if (access < Access::personal || access > Access::restricted)
        return false;
    switch (use) {
    case Use::owner:
        return self;
    case Use::disclosure:
        return access == Access::shared;
    case Use::professional:
        return access == Access::professional;
    case Use::history:
        return access == Access::historical;
    case Use::inspection:
        return true;
    }
    return false;
}
} // namespace detail
namespace {
using namespace detail;
const Journal *authorized_journal(const Root *root, EntityId principal, EntityId owner, Use use,
                                  Access access, bool decision = false) {
    if (!root || !principal.is_valid() || !owner.is_valid() || (!decision && root->partial()) ||
        !root->world.contains(principal) || !root->policy().memory_rules ||
        !audience_allowed(use, access, principal == owner) ||
        !root->policy().memory_rules->grant(root->world, principal, owner, use, access))
        return nullptr;
    return root->block().memories.find({owner, access});
}

ClaimValidity claim_validity(const Claim &claim, Tick now) noexcept {
    if (now < claim.begin)
        return ClaimValidity::future;
    if (claim.end && now >= claim.end)
        return ClaimValidity::expired;
    return ClaimValidity::current;
}

const Episode *latest_for(const Journal &journal, const Claim &claim) noexcept {
    const auto latest = std::find_if(journal.rbegin(), journal.rend(),
                                     [&](const Episode &item) { return item.fact.claim == claim; });
    return latest == journal.rend() ? nullptr : &*latest;
}

auto visible_digest(const std::vector<Recollection> &items) {
    Bytes out(0);
    for (const auto &v : items) {
        claim_bytes(out, v.claim);
        put(out, v.participant.value(), 8);
        put(out, v.occurred.has_value(), 1);
        put(out, v.occurred.value_or(0), 8);
        put(out, v.observed, 8);
        put(out, v.learned, 8);
        put(out, v.valid_until, 8);
        put(out, v.kind, 2);
        put(out, static_cast<U>(v.interpretation), 2);
        put(out, static_cast<U>(v.channel), 1);
        put(out, static_cast<U>(v.role), 1);
        put(out, v.relevance, 1);
        put(out, v.precision, 1);
        put(out, v.accessibility, 1);
        put(out, v.confidence, 1);
        put(out, v.withdrawn, 1);
        put(out, v.consolidated, 1);
        put(out, v.stale, 1);
        belief_bytes(out, v.then);
        belief_bytes(out, v.current);
    }
    return HistoryPersistence::hash(out);
}
} // namespace

bool detail::remembers_cause(const Root &root, EntityId owner, const AgendaRequest &cause, U tick) {
    const auto &policy = root.policy().memory_rules;
    if (!policy) return false;
    const auto access = policy->partition(cause, owner);
    const auto *journal = authorized_journal(&root, owner, owner, Use::owner, access, true);
    return journal && std::ranges::any_of(*journal, [&](const Episode &episode) {
        return episode.event == cause.key.id && !episode.withdrawn && episode.anchor <= tick && access_at(episode, tick);
    });
}

autonomy::Signals detail::memory_signals(const Root &root, EntityId owner, const autonomy::Rule &rule) {
    using autonomy::Signal;
    autonomy::Signals signals{};
    if (!rule.remembered_kind && !rule.belief)
        return signals;
    const auto *journal = authorized_journal(&root, owner, owner, Use::owner, rule.memory_access, true);
    if (!journal)
        return signals;
    const auto tick = root.timeline.now();
    const auto visible = [&](const Episode &episode) {
        return !episode.withdrawn && access_at(episode, tick) &&
            (!episode.fact.valid_until || tick < episode.fact.valid_until) &&
            claim_validity(episode.fact.claim, tick) == ClaimValidity::current;
    };
    if (rule.belief) {
        const auto *episode = latest_for(*journal, *rule.belief);
        if (episode && visible(*episode)) {
            const auto belief = episode->then;
            if (belief.stance >= Stance::possible) {
                const auto confidence = static_cast<std::int16_t>(belief.confidence);
                signals[static_cast<std::size_t>(Signal::belief)] =
                    belief.stance == Stance::doubts || belief.stance == Stance::rejects ? -confidence : confidence;
            }
        }
    }
    const auto fits = [&](const Episode &episode) {
        return episode.fact.kind == rule.remembered_kind &&
            (!rule.destination.is_valid() || episode.fact.participant == rule.destination) && visible(episode);
    };
    if (rule.remembered_kind) {
        auto recent = std::find_if(journal->rbegin(), journal->rend(), fits);
        if (recent != journal->rend())
            signals[static_cast<std::size_t>(Signal::memory)] =
                std::clamp<std::int16_t>(recent->fact.interpretation, -autonomy::signal_limit, autonomy::signal_limit);
        for (const auto &episode : *journal)
            if (fits(episode) && episode.fact.channel == Channel::participation)
                ++signals[static_cast<std::size_t>(Signal::experience)];
    }
    return signals;
}

std::optional<Results> Campaign::recall(EntityId principal, EntityId owner, const Search &q,
                                        const Continuation *token, std::size_t limit) const {
    if (!limit || limit > 64 || q.since > q.through)
        return {};
    const auto *j = authorized_journal(root.get(), principal, owner, q.use, q.access);
    if (!j)
        return {};
    std::vector<Recollection> visible;
    for (const auto &e : *j) {
        const auto &o = e.fact;
        const auto access = access_at(e, now());
        const bool stale = (o.valid_until && now() >= o.valid_until) ||
                           claim_validity(o.claim, now()) != ClaimValidity::current;
        if (!access || (q.claim && *q.claim != o.claim) || (q.kind && q.kind != o.kind) ||
            (q.participant.is_valid() && q.participant != o.participant) || e.learned < q.since ||
            e.learned > q.through || o.relevance < q.min_relevance || o.confidence < q.min_confidence ||
            (q.current_only && (stale || e.withdrawn)))
            continue;
        const auto *latest = latest_for(*j, o.claim);
        visible.push_back({o.claim, o.participant, o.occurred, o.observed, e.learned, o.valid_until, o.kind,
                           o.interpretation, o.channel, o.role, o.relevance, o.precision, access,
                           o.confidence, e.withdrawn, e.consolidated, stale, e.then, latest->then});
    }
    if (visible.empty())
        return {};
    // Equal visible ranks retain the order of acquisition inside this grant.
    std::stable_sort(visible.begin(), visible.end(), [](const auto &a, const auto &b) {
        return std::tie(a.relevance, a.learned, a.confidence) >
               std::tie(b.relevance, b.learned, b.confidence);
    });
    const auto start = token ? token->offset : 0;
    if (start >= visible.size())
        return {};
    const auto end = std::min(start + limit, visible.size());
    Results result;
    if (token || end < visible.size()) {
        Continuation next;
        next.session = root->session;
        next.principal = principal;
        next.owner = owner;
        next.search = q;
        next.offset = start;
        next.digest = visible_digest(visible);
        if (token && *token != next)
            return {};
        if (end < visible.size()) {
            next.offset = end;
            result.next = next;
        }
    }
    result.items.assign(visible.begin() + static_cast<std::ptrdiff_t>(start),
                        visible.begin() + static_cast<std::ptrdiff_t>(end));
    return result;
}
std::optional<PropositionStatus> Campaign::proposition(EntityId principal, EntityId owner,
                                                       const Claim &claim, Access access, Use use) const {
    const auto *journal = authorized_journal(root.get(), principal, owner, use, access);
    if (!journal)
        return {};
    const auto *latest = latest_for(*journal, claim);
    if (!latest)
        return {};
    return PropositionStatus{latest->then, claim_validity(claim, now())};
}
} // namespace corerpg::psych
