#pragma once
// UD-03.07 P03.2. Private contract substrate. No public activation, tag14,
// capture or restore dispatch until all writers and the reader are available.
#include <cstdint>
#include <array>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <tuple>
#include <vector>
#include <limits>
#include <corerpg/psychology.hpp>

namespace corerpg::psych::detail::demography {
using U = std::uint64_t;
using I = std::int64_t;
using W = std::uint32_t;
using Q = std::uint16_t;
using B = std::uint8_t;
using Hash = std::array<B,32>;
using Bytes = std::vector<B>;
inline constexpr U MiB = 1024*1024, infinite = std::numeric_limits<U>::max();

struct Num { B tag{}; U bits{}; W denominator{}; std::string key; bool operator==(const Num&) const = default; };
struct Property { std::string name, unit; B scale{}; Num value; };
struct Unit { U id{}, l{}, i{}, births{}, deaths{}, entries{}, exits{}, living{}; };
struct Type { U id{}; B cls{}, admits{}; Q reserved{}; U dev{}; W dev_version{}; U vital{}; W vital_version{}; U initial{}, unit{}; };
struct Template { U id{}, type{}; std::string definition; std::vector<Property> properties; };
struct Role { W id{}; B kind{}, optional{}; W min{}, max{}; std::vector<U> allowed; B parent{}; };
struct Outcome { B trigger{}; W id{}; B kind{}; W min{},max{}; U weight{}, continuation{}; };
struct Resource { W id{}; B operation{}; U account{}; W role{}; std::string property,unit; B direction{}; U amount{}; B refundable{}; };
struct Care { W id{}; B moment{}; W role{},measure{}; B direction{}; I amount{}; W denominator{}; U delay{}; std::string cause; };
struct Obligation { W kind{},role{}; std::string activity,reason; U effective{},delay{}; B mandatory{}; };
struct Rule {
    U id{}; W version{}; B modality{}; U output{},initial{},unit{},cohort{}; W stage{};
    U duration_min{},duration_max{},loss_max{},care_max{};
    I rate_min{}; W rate_min_den{1}; I rate_max{}; W rate_max_den{1}; I threshold{}; W threshold_den{1};
    W children{},concurrent{},changes{},obligations{},physical{},semantic{},steps{};
    std::vector<Role> roles; std::vector<Outcome> outcomes; std::vector<Resource> resources;
    std::vector<Care> care; std::vector<Obligation> obligations_spec; std::vector<U> rates;
};
struct WriteGrant { U principal{}, actor{},authority{},provenance{}; W mask{}; U scope{},type_rule{}; B structural{},consent{}; };
struct ReadGrant { U principal{},scope{}; W views{},purposes{}; B historical{},own{}; };
struct Catalog {
    W flags{}, features{}; U universe{},source{},policy{},max_id{},max_living{},max_latent{};
    W open{},members{},segments{},processes{},journal{},dedup{}; U canonical{},custody{}; W steps{};
    std::vector<Unit> units; std::vector<Type> types; std::vector<Template> templates; std::vector<Rule> rules;
    std::vector<WriteGrant> writes; std::vector<ReadGrant> reads;
    [[nodiscard]] const Unit* unit(U id) const noexcept;
    [[nodiscard]] const Type* type(U id) const noexcept;
    [[nodiscard]] const Template* initial(U id) const noexcept;
    [[nodiscard]] const Rule* rule(U id) const noexcept;
};
[[nodiscard]] W features(W flags) noexcept;
[[nodiscard]] bool valid(const Catalog&) noexcept;
[[nodiscard]] std::optional<Bytes> encode(const Catalog&);
[[nodiscard]] std::optional<Catalog> decode(std::span<const B>);
[[nodiscard]] Hash sha256(std::span<const B>);
[[nodiscard]] std::optional<Bytes> manifest_block(const Catalog&);
[[nodiscard]] std::optional<Hash> manifest_binding(const Catalog&, std::span<const B> manifest);
[[nodiscard]] bool permits(const Catalog&, U principal,U actor,U authority,U provenance,W operation,U scope,U type_rule,bool consent,bool structural) noexcept;

// All dimensions are distinct. cap is always the effective (smallest) limit.
// OR, F, root and generation are checked additionally, not extra copies.
enum class Dim : std::size_t {
    typed_bytes, origin_bytes, agenda, extension, source, control, metadata,
    entities, ids, terminal, pending, revisions, anchors, crosses, streams,
    properties, collections, physical, semantic, participants, dependencies, candidates,
    births, deaths, entries, exits, latent, identified, living, debit, credit,
    work, journal, dedup, processes, segments, custody, origin_record, canonical,
    members, envelope, root, generation, proof, direct, wakes, count
};
inline constexpr std::size_t dimensions=static_cast<std::size_t>(Dim::count);
struct Vector {
    std::array<U,dimensions> values{};
    U& operator[](Dim d) noexcept { return values[static_cast<std::size_t>(d)]; }
    U operator[](Dim d) const noexcept { return values[static_cast<std::size_t>(d)]; }
    bool operator==(const Vector&) const = default;
};
[[nodiscard]] std::optional<Vector> add(const Vector&,const Vector&) noexcept;
[[nodiscard]] std::optional<Vector> multiply(const Vector&,U) noexcept;
// add/multiply compose a single simultaneous operation. Sequential acts
// retain bytes and IDs but reuse their per-act execution envelope.
[[nodiscard]] std::optional<Vector> sequential(const Vector&,const Vector&) noexcept;
[[nodiscard]] bool fits(const Vector&,const Vector&) noexcept;
[[nodiscard]] bool admissible(const Vector&,const Vector&,const Vector&,const Vector&) noexcept;
// Compute all derived byte checks with E fixed. S already includes Oleg.
// No duplicate of F7, OR, or the envelope in the root sum.
struct Layout { U agenda{},save{},legacy_origin{},extension{},dev_rows{},dev_pending{},dev_binding{},custody{},streams{},entry_limit{}; bool dev{}; };
[[nodiscard]] std::optional<Vector> layout(const Layout&) noexcept;
[[nodiscard]] Vector caps(const Catalog&,const AgendaConfig&,U last_id,U revision,U archive_limit=128*MiB) noexcept;

struct Shape { // Sized from actual encoded vectors and provider lengths.
    std::array<U,11> vector_bytes{};
    U request{},receipt{},authority{},authentication{},external_framing{},direct{};
    U proof_before{},proof_after{},witnesses{},linked{}; // actual bytes, excluding vector headers
};
enum class Act : B { source=1,control,crossing };
struct Leg {
    Act act{};
    B selector{}; U agenda{},witness_bytes{},authentication{},direct{};
    // Full literal shape is mandatory for selector 0.
    std::optional<Shape> literal;
    U work{},physical{},semantic{},revisions{},terminal{},ids{},pending{},deaths{};
};
[[nodiscard]] std::optional<Vector> charge(const Leg&) noexcept;
// Finite closed branches. Peak cumulative usage of every component, never
// net against speculative release. Unknown costs are represented by nullopt.
using Branch=std::vector<std::optional<Vector>>;
[[nodiscard]] std::optional<Vector> maximum(std::span<const Branch>) noexcept;
struct Owner { B kind{}; U id{},scope{}; auto operator<=>(const Owner&) const = default; };
class Budget {
    friend class Stage;
    Vector cap_,used_,held_;
    bool recount(U identified,U latent) noexcept {
        if(latent>infinite-identified)return false;
        Vector next=used_;next[Dim::living]=identified+latent;next[Dim::identified]=identified;next[Dim::latent]=latent;
        if(!admissible(next,held_,{},cap_))return false;
        used_=next;return true;
    }
    std::map<Owner,Vector> owners_;
    Vector without(Owner) const noexcept;
public:
    explicit Budget(Vector cap,Vector used={});
    bool operator==(const Budget&)const=default;
    void swap(Budget& b) noexcept { std::swap(cap_,b.cap_); std::swap(used_,b.used_); std::swap(held_,b.held_); owners_.swap(b.owners_); }
    [[nodiscard]] bool reserve(Owner,const Vector&);
    [[nodiscard]] bool consume(Owner,const Vector& spent,const Vector& still_held);
    [[nodiscard]] bool replace(Owner,const Vector&);
    [[nodiscard]] const Vector& limit()const noexcept{return cap_;}
    [[nodiscard]] const Vector& used() const noexcept {return used_;}
    [[nodiscard]] const Vector& held() const noexcept {return held_;}
    [[nodiscard]] const Vector* reservation(Owner) const noexcept;
};

struct Counts { U v0{},b{},d{},e{},s{},l{},i{},reserved_d{}; bool operator==(const Counts&) const=default; };
struct Member { U id{},type{},unit{}; B life{}; U source{}; bool operator==(const Member&) const=default; };
struct Segment { U unit{},profile{}; W stage{}; B cls{}; U origin{}; W ordinal{}; U quantity{}; auto operator<=>(const Segment&) const=default; };
struct SegmentKey {
    U unit{},profile{}; W stage{}; B cls{}; U origin{}; W ordinal{};
    auto operator<=>(const SegmentKey&) const=default;
};
inline SegmentKey key_of(const Segment& s){return {s.unit,s.profile,s.stage,s.cls,s.origin,s.ordinal};}
inline Owner segment_owner(const SegmentKey& s){return {static_cast<B>(10+s.cls),s.origin,s.ordinal};}
struct Legacy { U group{},total{},latent{},issued{},excluded{}; bool operator==(const Legacy&)const=default; };
class Balance {
    friend struct CountView;
    Catalog catalog_;
    std::map<U,Counts> units_; // 0 is global
    std::map<U,Member> members_;
    std::vector<Segment> segments_;
    std::map<U,Legacy> legacy_;
    bool valid() const;
public:
    [[nodiscard]] static std::optional<Balance> seal(const Catalog&,std::span<const Member>,std::span<const Segment>,std::span<const Legacy>);
    void swap_same_catalog(Balance& b) noexcept { units_.swap(b.units_); members_.swap(b.members_); segments_.swap(b.segments_); legacy_.swap(b.legacy_); }
    [[nodiscard]] const Counts* counts(U id) const noexcept;
    [[nodiscard]] const Member* member(U id) const noexcept;
    // Private membership writer; transfer D reserve, preserve global on internal move.
    [[nodiscard]] bool birth(U first,U count,U type,U unit);
    [[nodiscard]] bool move(U id,U destination);
    [[nodiscard]] const Segment* segment(const SegmentKey&)const noexcept;
    std::span<const Segment> segments()const noexcept{return segments_;}
    const std::map<U,Legacy>& legacy()const noexcept{return legacy_;}
    [[nodiscard]] bool cohort_birth(const Segment&,U rule);
    [[nodiscard]] bool materialize(const SegmentKey&,U first,U count,U type);
    [[nodiscard]] bool cohort_death(const SegmentKey&,U quantity);
    [[nodiscard]] std::optional<SegmentKey> cohort_shift(const SegmentKey&,U quantity,W next);

    // Source and control are separate authenticated cuts in the staged Core.
    [[nodiscard]] bool source(U id,U event);
    [[nodiscard]] bool control(U id,U event);
    [[nodiscard]] bool reversible(U id,B next);
};
// A3 closed horizon. Inputs to the bound use deadlines of surviving anchors.
[[nodiscard]] bool horizon(U effective,U historical,U terminal,U deadline,U living,U future) noexcept;

enum class Writer : B { activate=1,raw,adult,legacy,composite,protected_edit,ordinary,vital,reversible,agenda,commitment,organization,temporal,process,birth,cohort_birth,new_member,membership,cohort,ack,persistence,view };
// Only implemented fixture writers admitted. No generic caller-supplied "all
// writers ready" switch; there is deliberately no ON production entry point.
[[nodiscard]] bool fixture_writer(Writer) noexcept;
[[nodiscard]] bool production_ready(W flags) noexcept;

} // namespace corerpg::psych::detail::demography
