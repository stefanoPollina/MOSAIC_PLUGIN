#define private public
#include "dsp/TableEngine.h"
#undef private
#include <cstdio>
#include <fstream>
#include <sstream>
#include <cmath>
static std::string slurp (const char* p) { std::ifstream f (p); std::stringstream s; s << f.rdbuf(); return s.str(); }
using namespace mosaic;
static std::vector<float> run(bool mx, int& frameOut){
  const double sr=48000; auto bank=std::make_shared<wt::Bank>(); bank->load(slurp("ui/wtbank.json"));
  auto st=json::parse("{\"wtLab\":{\"on\":true,\"table\":\"WT17\",\"scan\":0.2,\"mode\":\"blend\"}}");
  TableEngine te; te.setBank(bank); te.prepare(sr); te.setState(st,0); te.setWaves(buildTableWaves(*bank,te.settings(),sr),0);
  std::vector<float> out; float fm[128]={};
  te.noteOn(1,57,100,"A",0.0,true,0);
  for(int b=0;b<200;b++){ double now=b*128/sr; if(mx&&b%6==0) te.setMx(0.5*std::sin(b*0.05),true,now);
    double sc,mo; te.mxSources(now,sc,mo); if(b==100&&mx) printf("WT SCAN source %.3f (scan .2 + offset %.3f)\n",sc,te.mxOff);
    float L[128]={},R[128]={}; te.process(L,R,fm,128,(long long)b*128); for(int i=0;i<128;i++) out.push_back(L[i]); }
  frameOut=te.voices.empty()?-9:te.voices[0]->frame; return out; }
int main(){ int f1,f2; auto a=run(true,f1), b=run(false,f2); double d=0,pk=0; for(size_t i=0;i<a.size();i++){d=std::max(d,(double)std::abs(a[i]-b[i]));pk=std::max(pk,(double)std::abs(b[i]));}
 printf("%s the matrix moves the scan: frame %d (unrouted %d), output differs by %.3f (peak %.3f)\n",(f1>=0&&f2<0&&d>0.01)?"PASS":"FAIL",f1,f2,d,pk); }
