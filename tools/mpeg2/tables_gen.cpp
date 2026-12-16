#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <vector>
typedef int8_t s8;
#include "<TOOLS_DIR>/pcsx2-mcp-src/pcsx2/IPU/mpeg2_vlc.h"
struct R{int len;int a,b,c;bool ok;};
#include <functional>
using Fn=std::function<R(uint32_t)>;
static std::string bits(uint32_t p,int len,int width){std::string s;for(int i=0;i<len;i++)s+=((p>>(width-1-i))&1)?'1':'0';return s;}
static void emit(const char*name,int width,Fn f,int nvals){
  std::map<std::string,R> m;bool bad=false;
  for(uint32_t p=0;p<(1u<<width);p++){R r=f(p);if(!r.ok||r.len==0)continue;std::string c=bits(p,r.len,width);
    auto it=m.find(c);if(it==m.end())m[c]=r;else if(it->second.a!=r.a||it->second.b!=r.b||it->second.c!=r.c){bad=true;printf("// CONFLICT %s %s\n",name,c.c_str());}}
  // prefix-free + Kraft
  double k=0;for(auto&e:m)k+=1.0/(1<<e.first.size());
  printf("// %s: %zu codes, Kraft %.6f%s\n",name,m.size(),k,bad?" BAD":"");
  printf("const Code %s[] = {\n",name);
  for(auto&e:m){printf("    {\"%s\", %d",e.first.c_str(),e.second.a);printf(", %d",nvals>1?e.second.b:0);printf("},\n");}
  printf("};\n");
}
static uint32_t UB(uint32_t p,int w,int n){return p>>(w-n);}
int main(){
  // MBA (16 bit window)
  emit("kMba",16,[](uint32_t p)->R{ if(p>=4096){auto t=MBA.mba5[UB(p,16,5)-2];return {t.len,t.mba+1,0,0,true};}
     if(p>=768){auto t=MBA.mba11[UB(p,16,11)-24];return {t.len,t.mba+1,0,0,true};} return {0,0,0,0,false};},1);
  emit("kMbI",2,[](uint32_t p)->R{ if(p==0)return{0,0,0,0,false};auto t=MB_I[p>>1];return {t.len,t.modes,0,0,true};},1);
  emit("kMbP",6,[](uint32_t p)->R{ if(p==0)return{0,0,0,0,false};auto t=MB_P[p>>1];return {t.len,t.modes,0,0,true};},1);
  emit("kMbB",6,[](uint32_t p)->R{ if(p==0)return{0,0,0,0,false};auto t=MB_B[p];return {t.len,t.modes,0,0,true};},1);
  emit("kCbp",16,[](uint32_t p)->R{ if(p>=0x2000){auto t=CBP_7[UB(p,16,7)-16];return {t.len,t.cbp,0,0,true};}
     auto t=CBP_9[UB(p,16,9)];return {t.len,t.cbp,0,0,t.len!=0};},1);
  emit("kMotion",16,[](uint32_t p)->R{ if(p&0x8000)return{1,0,0,0,true};
     const MVtab*t; if((p&0xf000)||((p&0xfc00)==0x0c00))t=MV_4+UB(p,16,4);else t=MV_10+UB(p,16,10);
     if(t->len==0||(t->len==10&&t->delta==0))return{0,0,0,0,false};return {t->len,t->delta+1,0,0,true};},1);
  emit("kDmv",2,[](uint32_t p)->R{auto t=DMV_2[p];return {t.len,t.dmv,0,0,true};},1);
  emit("kDcLuma",9,[](uint32_t p)->R{uint32_t c=UB(p,9,5);if(c<31){auto t=DCtable.lum0[c];return{t.len,t.size,0,0,true};}
     auto t=DCtable.lum1[p-0x1f0];return{t.len,t.size,0,0,true};},1);
  emit("kDcChroma",10,[](uint32_t p)->R{uint32_t c=UB(p,10,5);if(c<31){auto t=DCtable.chrom0[c];return{t.len,t.size,0,0,true};}
     auto t=DCtable.chrom1[p-0x3e0];return{t.len,t.size,0,0,true};},1);
  for(int ivlc=0;ivlc<2;ivlc++){
    auto f=[ivlc](uint32_t code)->R{
      const DCTtab*tab;
      if(code>=16384&&!ivlc)tab=&DCT.next[(code>>12)-4];
      else if(code>=1024)tab=ivlc?&DCT.tab0a[(code>>8)-4]:&DCT.tab0[(code>>8)-4];
      else if(code>=512)tab=ivlc?&DCT.tab1a[(code>>6)-8]:&DCT.tab1[(code>>6)-8];
      else if(code>=256)tab=&DCT.tab2[(code>>4)-16];
      else if(code>=128)tab=&DCT.tab3[(code>>3)-16];
      else if(code>=64)tab=&DCT.tab4[(code>>2)-16];
      else if(code>=32)tab=&DCT.tab5[(code>>1)-16];
      else if(code>=16)tab=&DCT.tab6[code-16];
      else return {0,0,0,0,false};
      return {tab->len,tab->run,tab->level,0,tab->len!=0};};
    emit(ivlc?"kDctB15":"kDctB14",16,f,2);
  }
  // first coefficient of non-intra block
  emit("kDctFirst",16,[](uint32_t code)->R{ if(code>=16384){auto t=DCT.first[(code>>12)-4];return{t.len,t.run,t.level,0,true};} return{0,0,0,0,false};},2);
}
