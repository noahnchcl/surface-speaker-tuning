/* SPDX-License-Identifier: MIT
 * Microsoft Surface speaker processing as a LADSPA plugin (48 kHz, stereo).
 *
 * Signal path, following the structure of the SurfaceAPO tuning files:
 *   boost + limiter -> volume -> main EQ -> volume dependent low/high shelf
 *   -> multiband compressor -> narrow band limiters ("Crystal") -> output limiter
 *
 * The EQ curves are exact. The dynamics are a re-implementation from the parameter names only;
 * no Microsoft code was used or looked at. tuning.h is generated on the user's machine. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <xmmintrin.h>
#include "tuning.h"
/* --- minimal LADSPA 1.1 interface --- */
typedef float D; typedef void *H;
typedef struct { int hints; D lo, up; } Hint;
typedef struct Desc { unsigned long id; const char *label; int props; const char *name,*maker,*copy;
  unsigned long nports; const int *ports; const char *const *names; const Hint *hints; void *impl;
  H (*inst)(const struct Desc*,unsigned long); void (*conn)(H,unsigned long,D*); void (*act)(H);
  void (*run)(H,unsigned long); void (*radd)(H,unsigned long); void (*sgain)(H,D); void (*deact)(H); void (*clean)(H); } Desc;
#define FS 48000.0
#define BL 32          /* control rate, power of two */
#define LA 480         /* 10 ms look-ahead */
typedef struct { double a,b; } Z;
typedef struct { double b0,b1,b2,a1,a2; } Q;
static inline double bq(const Q*q,Z*z,double x){ double y=q->b0*x+z->a; z->a=q->b1*x-q->a1*y+z->b; z->b=q->b2*x-q->a2*y; return y; }
static Q mk(const double*c){ Q q={c[0],c[1],c[2],c[3],c[4]}; return q; }
static Q rbj(int t,double f,double q_){ double w=2*M_PI*f/FS,c=cos(w),al=sin(w)/(2*q_),a0=1+al; Q q;
  if(t==0){ q.b0=q.b2=(1-c)/2; q.b1=1-c; } else if(t==1){ q.b0=q.b2=(1+c)/2; q.b1=-(1+c); }
  else if(t==2){ q.b0=al; q.b1=0; q.b2=-al; } else { q.b0=1-al; q.b1=-2*c; q.b2=1+al; }
  q.b0/=a0;q.b1/=a0;q.b2/=a0;q.a1=-2*c/a0;q.a2=(1-al)/a0; return q; }
typedef struct { double env; int hold; } Env;
static inline double env(Env*e,double x,double at,int ho,double re){
  if(x>=e->env){ e->env+=(x-e->env)*at; e->hold=ho; } else if(e->hold>0) e->hold--; else e->env+=(x-e->env)*re; return e->env; }
static double coef(double ms){ return 1-exp(-1/(ms*FS/1000)); }
typedef struct { double dl[2][LA]; int dp; double mq[LA+1]; long mt[LA+1]; int mh,mn; long t; double box[LA],sum,rel; } Lim;
static void lim0(Lim*s){ memset(s,0,sizeof*s); for(int i=0;i<LA;i++) s->box[i]=1; s->sum=LA; s->rel=1; }
/* limiter: sliding minimum + 10 ms average, ceiling -0.1 dB, delays by LA */
static inline void lim(Lim*s,double*x,double rl){
  double pk=fmax(fabs(x[0]),fabs(x[1])), g=pk>0.98855?0.98855/pk:1;
  while(s->mn&&s->mq[(s->mh+s->mn-1)%(LA+1)]>=g) s->mn--;
  int e=(s->mh+s->mn)%(LA+1); s->mq[e]=g; s->mt[e]=s->t; s->mn++;
  if(s->mt[s->mh]<s->t-LA){ s->mh=(s->mh+1)%(LA+1); s->mn--; }
  double mi=s->mq[s->mh]; s->rel=mi<s->rel?mi:s->rel+(mi-s->rel)*rl; s->t++;
  s->sum+=s->rel-s->box[s->dp]; s->box[s->dp]=s->rel; double gg=s->sum/LA;
  for(int c=0;c<2;c++){ double y=s->dl[c][s->dp]; s->dl[c][s->dp]=x[c]; y*=gg; x[c]=y>1?1:y<-1?-1:y; }
  if(++s->dp>=LA){ s->dp=0; double q=0; for(int k=0;k<LA;k++)q+=s->box[k]; s->sum=q; } }
typedef struct { D*p[8]; double vol,vdb; int pos,set;
  Q eq[2][NEQ],ls[2],hs[2],lp[NX],hp[NX],ap[NX],cr[NCR];
  Z zeq[2][NEQ],zls[2],zhs[2],zlp[2][NX][2],zhp[2][NX][2],zap[2][NB][NX],zcr[2][NCR];
  Env eb[NB],ec[NCR]; double gb[NB],pre[NB],gc[NCR]; double at[NB],re[NB],cat[NCR],cre[NCR],clim[NCR]; int ho[NB],cho[NCR];
  Lim pre_lim,out_lim; } S;
/* position in a volume table: 0 = loudest set, table size = quietest */
static double position(const double*vt,double db){ int n=NSET-1; double hi=0;
  for(int i=0;i<n;i++){ if(db>=vt[i]) return db>=hi?i:i+(hi-db)/(hi-vt[i]); hi=vt[i]; }
  return n; }
/* interpolate everything that depends on the volume */
static void volume_dependent(S*s){ double q[5],xl=position(LS_V,s->vdb),xh=position(HS_V,s->vdb);
  int i=(int)xl,j=(int)xh; if(i>NSET-2)i=NSET-2; if(j>NSET-2)j=NSET-2;
  double f=xl-i,g=xh-j;
  for(int c=0;c<2;c++){
    for(int k=0;k<5;k++) q[k]=LS[c][i][k]*(1-f)+LS[c][i+1][k]*f;
    s->ls[c]=mk(q);
    for(int k=0;k<5;k++) q[k]=HS[c][j][k]*(1-g)+HS[c][j+1][k]*g;
    s->hs[c]=mk(q); }
  s->set=(int)(position(B_V,s->vdb)+.5);
  for(int k=0;k<NB;k++) s->pre[k]=pow(10,B_PRE[s->set][k]/20); }
static void act(H h){ S*s=h; D*p[8]; memcpy(p,s->p,sizeof p); memset(s,0,sizeof*s); memcpy(s->p,p,sizeof p);
  for(int c=0;c<2;c++) for(int i=0;i<NEQ;i++) s->eq[c][i]=mk(EQ[c][i]);
  for(int i=0;i<NX;i++){ s->lp[i]=rbj(0,XF[i],M_SQRT1_2); s->hp[i]=rbj(1,XF[i],M_SQRT1_2); s->ap[i]=rbj(3,XF[i],M_SQRT1_2); }
  for(int i=0;i<NB;i++){ s->at[i]=coef(B_AT[i]); s->re[i]=coef(B_RE[i]); s->ho[i]=(int)(B_HO[i]*FS/1000); s->gb[i]=1; }
  for(int i=0;i<NCR;i++){ s->cr[i]=rbj(2,CR_F[i],CR_F[i]/CR_B[i]); s->cat[i]=coef(CR_AT[i]); s->cre[i]=coef(CR_RE[i]);
    s->cho[i]=(int)(CR_HO[i]*FS/1000); s->clim[i]=pow(10,CR_L[i]/20); s->gc[i]=1; }
  s->vol=-1; lim0(&s->pre_lim); lim0(&s->out_lim); }
static H inst(const Desc*d,unsigned long r){ (void)d; if(r!=48000) return 0; S*s=calloc(1,sizeof(S)); if(s) act(s); return s; }
static void conn(H h,unsigned long i,D*p){ if(i<8)((S*)h)->p[i]=p; }
static double comp(double e,double th,double ra){ /* level (linear) -> gain */
  if(e<1e-6||ra<=1) return 1;
  double l=20*log10(e); return l<=th?1:pow(10,(th-l)*(1-1/ra)/20); }
static void run(H h,unsigned long n){ S*s=h; unsigned cs=_mm_getcsr(); _mm_setcsr(cs|0x8040);
  const double rl=coef(60);
  double v=s->p[4]?*s->p[4]:1, vr=s->p[5]?*s->p[5]:v; if(!(v>=0))v=0; if(v>1)v=1; if(!(vr>=0))vr=0; if(vr>1)vr=1;
  double zl=v>vr?v:vr, bal[2]={zl>0?v/zl:0,zl>0?vr/zl:0};
  /* PipeWire sliders are cubic, Windows is roughly s^1.75. Without this the result is too quiet and too bassy. */
  zl=pow(zl,1.75/3); double bo=s->p[7]?*s->p[7]:0; if(!(bo>=0))bo=0; if(bo>9)bo=9; bo=pow(10,bo/20); int an=!(s->p[6]&&*s->p[6]>0.5);
  if(s->vol<0){ s->vol=zl; s->vdb=zl>1e-4?20*log10(zl):-80; volume_dependent(s); }
  double kv=coef(30);
  for(unsigned long i=0;i<n;i++){
    s->vol+=(zl-s->vol)*kv;
    if(++s->pos>=BL){ s->pos=0; double d=s->vol>1e-4?20*log10(s->vol):-80; if(fabs(d-s->vdb)>0.005){ s->vdb=d; volume_dependent(s);} }
    double x[2],b[NB][2];
    for(int c=0;c<2;c++){ double y=s->p[c][i]; if(!isfinite(y))y=0; if(y>8)y=8; if(y<-8)y=-8; x[c]=an?y*bo:y; }
    lim(&s->pre_lim,x,rl);   /* also in bypass, keeps the delay constant */
    for(int c=0;c<2;c++){ double y=x[c]*s->vol*bal[c];
      if(an){ for(int k=0;k<NEQ;k++) y=bq(&s->eq[c][k],&s->zeq[c][k],y);
        y=bq(&s->ls[c],&s->zls[c],y); y=bq(&s->hs[c],&s->zhs[c],y);
        /* LR4 crossovers from low to high, lower bands phase aligned with all-passes */
        for(int k=0;k<NX;k++){ double lo=bq(&s->lp[k],&s->zlp[c][k][1],bq(&s->lp[k],&s->zlp[c][k][0],y));
          y=bq(&s->hp[k],&s->zhp[c][k][1],bq(&s->hp[k],&s->zhp[c][k][0],y));
          for(int j=k+1;j<NX;j++) lo=bq(&s->ap[j],&s->zap[c][k][j],lo);
          b[k][c]=lo*s->pre[k]; }
        b[NB-1][c]=y*s->pre[NB-1]; }
      x[c]=y; }
    if(an){ x[0]=x[1]=0;
      for(int k=0;k<NB;k++){ double e=env(&s->eb[k],fmax(fabs(b[k][0]),fabs(b[k][1])),s->at[k],s->ho[k],s->re[k]);
        if((s->pos&7)==0) s->gb[k]=comp(e,B_TH[s->set][k],B_RA[s->set][k]);
        x[0]+=b[k][0]*s->gb[k]; x[1]+=b[k][1]*s->gb[k]; }
      for(int k=0;k<NCR;k++){ double m[2]; for(int c=0;c<2;c++) m[c]=bq(&s->cr[k],&s->zcr[c][k],x[c]);
        double e=env(&s->ec[k],fmax(fabs(m[0]),fabs(m[1])),s->cat[k],s->cho[k],s->cre[k]);
        if((s->pos&7)==0) s->gc[k]=e>s->clim[k]?s->clim[k]/e:1;
        for(int c=0;c<2;c++) x[c]-=(1-s->gc[k])*m[c]; } }
    lim(&s->out_lim,x,rl);
    for(int c=0;c<2;c++) s->p[2+c][i]=(D)x[c];
  }
  _mm_setcsr(cs); }
static void clean(H h){ free(h); }
static const int PT[8]={1|8,1|8,2|8,2|8,1|4,1|4,1|4,1|4};
static const char*const PN[8]={"In L","In R","Out L","Out R","Volume L","Volume R","Bypass","Boost dB"};
static const Hint HI[8]={{0},{0},{0},{0},{1|2|0x240,0,1},{1|2|0x240,0,1},{4|0x200,0,1},{1|2|0x200,0,9}};
static const Desc DE={0x5359,"surface_tuning",0,"Surface speaker tuning","surface-speaker-tuning contributors","MIT",8,PT,PN,HI,0,inst,conn,act,run,0,0,0,clean};
const Desc*ladspa_descriptor(unsigned long i){ return i?0:&DE; }
