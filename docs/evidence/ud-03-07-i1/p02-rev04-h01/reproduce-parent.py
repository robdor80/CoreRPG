"""Generate the genuine negative images with the REV-02 writer.

Run from a clean checkout of bd97e4470300cfd3bf63832a4be010d0647b41aa,
passing the path of the candidate's tests/time19/development.cpp and
an output path for the generated probe source. Compile with that
checkout's library and headers. No bytes or custody are patched.
"""
import pathlib
import sys
candidate = pathlib.Path(sys.argv[1]).read_text()
probe = candidate[candidate.index("void historical_frontier("):candidate.index("void staffing_privacy()")]
old = pathlib.Path("tests/time19/development.cpp").read_text()
old = old[:old.index("int main(")]
old = old[:old.rfind("}")] + probe + "\n}\n"
old += """int main(int argc,char** argv) {
    try { if(argc!=2) return 2; historical_frontier(argv[1],true); return 0; }
    catch (const std::exception& e) {std::cerr<<e.what()<<'\\n';return 1;}
}
"""
pathlib.Path(sys.argv[2]).write_text(old)
