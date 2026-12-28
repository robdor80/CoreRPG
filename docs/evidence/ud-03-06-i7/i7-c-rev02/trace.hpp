// Linux/glibc diagnostic executable only. No replacement allocator or allocation headers.
#include <malloc.h>
#include <cstring>
#include <ctime>
static size_t live_bytes, high_bytes;
static bool tracing;
static void mark(const char* label, size_t size=0, size_t cap=0) {
    if (!tracing) return;
    timespec t{};
    clock_gettime(CLOCK_MONOTONIC, &t);
    auto m = mallinfo2();
    auto mem = metrics::memory();
    size_t priv=0, rss=0, k;
    char line[256];
    auto file = fopen("/proc/self/smaps_rollup","r");
    check(file);
    while (fgets(line,sizeof line,file)) {
        if (sscanf(line,"Rss: %zu",&k)==1) rss=k;
        if (sscanf(line,"Private_Clean: %zu",&k)==1 || sscanf(line,"Private_Dirty: %zu",&k)==1) priv+=k;
    }
    fclose(file);
    fprintf(stderr,"TRACE,%ld,%s,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu\n",
        t.tv_sec*1000000000+t.tv_nsec,label,mem.rss,mem.peak,rss,priv,live_bytes,high_bytes,
        m.uordblks+m.hblkhd,m.fordblks,m.hblkhd,requested,size,cap);
    high_bytes=live_bytes;
}
void phase_mark(const char* label,size_t size,size_t capacity) { mark(label,size,capacity); }
static void dump(const char* path,const Bytes& b) {
    auto f=fopen(path,"wb");
    check(f && fwrite(b.data(),1,b.size(),f)==b.size() && !fclose(f));
    print_digest(path,b);
}
static Bytes read_image(const char* path) {
    auto f=fopen(path,"rb");
    check(f && !fseek(f,0,SEEK_END));
    Bytes b(ftell(f));
    rewind(f);
    check(fread(b.data(),1,b.size(),f)==b.size() && !fclose(f));
    return b;
}
// Private scratch fixture, same compiler/ABI, only ever read our own generated data.
// No pointers, policies or callbacks are transferred.
static void seal_fixture(bonds::Seal& s,bool write) {
    auto f=fopen("seal.bin",write?"wb":"rb");
    check(f);
    auto scalar=[&](auto& v){
        static_assert(std::is_trivially_copyable_v<std::remove_reference_t<decltype(v)>>);
        check((write?fwrite(&v,sizeof v,1,f):fread(&v,sizeof v,1,f))==1);
    };
    auto array=[&](auto& a){
        size_t n=a.size();
        scalar(n);
        check(n<=100000);
        if (!write) a.resize(n);
        for(auto& x:a) scalar(x);
    };
    scalar(s.tick); scalar(s.revision); scalar(s.terminals); scalar(s.entities);
    scalar(s.generation); scalar(s.prefix); scalar(s.descriptor); scalar(s.lineage);
    scalar(s.migration); array(s.annex); array(s.modes); array(s.inherited);
    size_t count=s.members.size();
    scalar(count);
    check(count==10000);
    if (!write) s.members.resize(count);
    for(auto& [id,life]:s.members){scalar(id);scalar(life);}
    std::vector<U> pending(s.pending.begin(),s.pending.end());
    array(pending);
    if (!write) s.pending.insert(pending.begin(),pending.end());
    check(!fclose(f));
}
