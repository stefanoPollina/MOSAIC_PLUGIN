#include "elements/ElementsHost.h"
#include <cstdio>
#include <cmath>
#include <string>
using namespace mosaic;
static double run(const std::string& lab, const double* mod, std::vector<float>& out){
  ElementsHost h; h.prepare(48000); h.setPatch(lab); float bl[128],br[128],dl[128],dr[128];
  for(int b=0;b<400;b++){ std::fill(bl,bl+128,0.f);std::fill(br,br+128,0.f);std::fill(dl,dl+128,0.f);std::fill(dr,dr+128,0.f);
    if(b==1){ if(mod) h.setMod(mod); h.noteOn(7,60,0.8,0,b*128/48000.0); }
    h.process(bl,br,dl,dr,(long long)b*128); for(int i=0;i<128;i++) out.push_back(bl[i]); }
  return h.level(); }
int main(){ std::vector<float> a,b,c; const double m[10]={0.3,-0.2,0,0.1,-0.4,0.2,0,0,0,0};
  double la=run("{\"on\":true,\"force\":0.4,\"position\":0.5,\"water\":0.2,\"cutoff\":0.9,\"reso\":0.1}",m,a);
  run("{\"on\":true,\"force\":0.7,\"position\":0.3,\"water\":0.3,\"cutoff\":0.5,\"reso\":0.3}",nullptr,b);
  run("{\"on\":true,\"force\":0.4,\"position\":0.5,\"water\":0.2,\"cutoff\":0.9,\"reso\":0.1}",nullptr,c);
  double d1=0,d2=0,pk=0; for(size_t i=0;i<a.size();i++){d1=std::max(d1,(double)std::abs(a[i]-b[i]));d2=std::max(d2,(double)std::abs(a[i]-c[i]));pk=std::max(pk,(double)std::abs(a[i]));}
  printf("%s offsets = the same knobs moved: max diff %.2e (vs unmodulated %.3f, peak %.3f), level %.3f\n", d1<1e-7?"PASS":"FAIL", d1,d2,pk,la); }
