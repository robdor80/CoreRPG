from pathlib import Path
src=Path('tests/time19/development.cpp').read_text()
i=src.index('        check(Engine::activate_development(c,profiles,rows)==completed);',src.index('void boundary('))
src=src[:i]+'''        if (scenario==1) {
            const auto disposition=Engine::activate_development(c,profiles,rows);
            if(disposition==completed && v2) {
                std::cout<<"RED: activation accepted, helper direct rejected="<<(Engine::confirm_terminal(c,make_request(c,0,helper),{}).status==limit_exceeded)
                         <<", scheduled rejected="<<(c.schedule(make_request(c,0,helper))==limit_exceeded)<<std::endl;
            }
            if(disposition==completed && !v2) {
                until(c,9);
                std::cout<<"RED: activation accepted, authentic V1 crossing blocked="<<(c.advance(10,{}).status==limit_exceeded)<<std::endl;
            }
            check(disposition==limit_exceeded && c.serialize_once()==prefix);
            return;
        }
''' +src[i:]
src=src[:src.index('int main(')]+'''int main() {
    unsigned failures{};
    for(bool integrated:{false,true}) for(bool v2:{false,true}) {
        try {boundary(integrated,v2,{});} catch(const std::exception& e){++failures;std::cout<<e.what()<<std::endl;}
    }
    return failures?1:0;
}
'''
Path('build/h01/red.cpp').write_text(src)
