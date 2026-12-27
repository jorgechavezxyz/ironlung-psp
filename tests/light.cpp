// light: the kept fire light must give the same corners as working everything out again (LIGHT_OLD is the version before), also when a pass is cut into pieces
#include "room.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
void LIGHT_OLD(const RoomFile&, float, const RoomLook&, RoomVtx*, const float*, int, int);
int main() { char p[600]; snprintf(p,600,"%s/data/psp/room.bin",getenv("WORK")); FILE* f=fopen(p,"rb"); fseek(f,0,SEEK_END); long n=ftell(f); fseek(f,0,SEEK_SET); void* d=malloc(n); fread(d,1,n,f); auto r=(const RoomFile*)d;
 RoomLook look; look.set(r->gain,1.15f); auto A=(RoomVtx*)calloc(r->nVert,16), B=(RoomVtx*)calloc(r->nVert,16); float fires[10]={0}; srand(1); long bad=0;
 for (int t=0;t<3000;t++){ if(rand()%5==0) fires[rand()%10]=(rand()%101)/100.f; if(rand()%200==0) memset(fires,0,sizeof fires); float bulb=1.1f+(rand()%100)/100.f; look.grey=rand()%50==0;
  if(rand()%9==0) for(float&q:look.tint) q=(rand()%200)/100.f; if (t%3) lightRoom(*r,bulb,look,A,fires); else { int k=rand()%r->nBatch; lightRoom(*r,bulb,look,A,fires,0,k); float g[10]={.5f,.1f}; if (t%2) lightRoom(*r,bulb,look,A,g,k,k+3); lightRoom(*r,bulb,look,A,fires,k,1<<30); } LIGHT_OLD(*r,bulb,look,B,fires,0,1<<30); for(int i=0;i<r->nVert;i++) bad+=A[i].col!=B[i].col; }
 printf("different corners: %ld in 3000 relights\n",bad); return bad>0; }
