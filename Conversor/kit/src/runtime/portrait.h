/* The classic bars' portraits: a fighter's head and shoulders from his own model on the player's disc, in a light of ours
   (soft, with a shine on the hair and shade in the folds), brought to 60 x 69 dots of fifteen colours mixed in a chequer, as
   the 16-bit games had theirs. (only preview.c includes it; tried out in _ferramentas/rostos-pixel/3d) */
enum { FW_ = PIXEL_W, FH_ = PIXEL_H, SS = 7, BW = FW_*SS, BH = FH_*SS, NCOR = 15 };
typedef struct { float z, n[3], a[3], own; uint8_t on; } Gb;
static int g_tone=TONES-1, g_who;
static Gb *gb;
typedef struct { float x,y,z,n[3],u,v; } Gv;
static const struct { float turn, zoom, dx, dy; } g_cam[64] = {[35]={0,.62f}};
static int mix_of(const Tex*t){ static const uint32_t*was[64]; static uint8_t is[64]; static int n; if(!t){n=0;return 0;} for(int i=0;i<n;i++)if(was[i]==t->px)return is[i];
  int z=0,f=0; for(int i=0;i<t->w*t->h;i++)z+=!(t->px[i]>>24),f+=t->px[i]>>24>200; if(n==64)n=0; was[n]=t->px,is[n]=t->w>=128&&z>t->w*t->h/3&&f>50&&f<t->w*t->h/6; return is[n++]; }
static struct { int on, a, b; float up, more, wide; } s_line;     /* a linha da boca fechada */
static float cl(float v){return v<0?0:v>1?1:v;}
static void gtri(const Gv*a,const Gv*b,const Gv*c,const Run*r,const Tex*t){
  float A=(b->x-a->x)*(c->y-a->y)-(c->x-a->x)*(b->y-a->y); if(fabsf(A)<1e-4f)return;
  const int ball=g_who==14&&t&&mix_of(t)&&a->u*128>90&&a->u*128<120&&a->v*128>92&&a->v*128<120;      /* (o globo do olho dele, a parte e sem pupila que se veja) */
  int x0=(int)ceilf(fminf(a->x,fminf(b->x,c->x))),x1=(int)floorf(fmaxf(a->x,fmaxf(b->x,c->x))),y0=(int)ceilf(fminf(a->y,fminf(b->y,c->y))),y1=(int)floorf(fmaxf(a->y,fmaxf(b->y,c->y)));
  if(x0<0)x0=0; if(y0<0)y0=0; if(x1>=BW)x1=BW-1; if(y1>=BH)y1=BH-1;
  for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){
    float wa=((b->x-x)*(c->y-y)-(c->x-x)*(b->y-y))/A,wb=((c->x-x)*(a->y-y)-(a->x-x)*(c->y-y))/A,wc=1-wa-wb; if(wa<0||wb<0||wc<0)continue;
    float z=wa*a->z+wb*b->z+wc*c->z; Gb*g=&gb[y*BW+x]; if(g->on&&z<=g->z)continue;
    float q[3]={255,255,255},own=0;
    if(t){ float fu=(wa*a->u+wb*b->u+wc*c->u)*t->w-.5f,fv=(wa*a->v+wb*b->v+wc*c->v)*t->h-.5f; int iu=(int)floorf(fu),iv=(int)floorf(fv); float du=fu-iu,dv=fv-iv; q[0]=q[1]=q[2]=0; float al=0;
      for(int k=0;k<4;k++){uint32_t p=t->px[((iv+(k>>1))&(t->h-1))*t->w+((iu+(k&1))&(t->w-1))]; float w=(k&1?du:1-du)*(k>>1?dv:1-dv); al+=w*(p>>24); for(int i=0;i<3;i++)q[i]+=w*(p>>8*i&255);} if(r->both&&!mix_of(t)&&al<90)continue; if(mix_of(t))own=al/255; }
    const int tn=g_tone;
    for(int i=0;i<3;i++){ g->a[i]=cl((q[i]*(r->tint>>8*i&255)/255-r->dim[tn][i]*(1-own))/255); g->n[i]=wa*a->n[i]+wb*b->n[i]+wc*c->n[i]; }
    float l=sqrtf(g->n[0]*g->n[0]+g->n[1]*g->n[1]+g->n[2]*g->n[2]); if(l>1e-4f)for(int i=0;i<3;i++)g->n[i]/=l; else g->n[2]=1;
    if(g_who==35&&own<.5f&&g->a[0]>.82f&&g->a[1]>.82f)for(int i=0;i<3;i++)g->a[i]=(q[i]/255)*(float[3]){.93f,.72f,.50f}[i];      /* (a pele dele brilha branca) */
    g->z=z,g->on=ball?2:1,g->own=own; }
}
static float depth(int x,int y){ if(x<0||y<0||x>=BW||y>=BH||!gb[y*BW+x].on)return -99; return gb[y*BW+x].z; }
static float hs1(int i){uint32_t h=(uint32_t)i*2654435761u;h^=h>>15;h*=2246822519u;h^=h>>13;return (h&65535)/65535.f;}
static float ns(float v){int i=(int)floorf(v);float f=v-i;f=f*f*(3-2*f);return hs1(i)*(1-f)+hs1(i+1)*f;}
static float lu(const Gb*g){return .299f*g->a[0]+.587f*g->a[1]+.114f*g->a[2];}
static int hair(int x,int y){ int n=0; for(int i=0;i<8;i++){static const int8_t o[8][2]={{1,0},{-1,0},{0,1},{0,-1},{1,1},{-1,1},{1,-1},{-1,-1}}; int X=x+o[i][0]*11,Y=y+o[i][1]*11; if(X<0||Y<0||X>=BW||Y>=BH||!gb[Y*BW+X].on||lu(&gb[Y*BW+X])<.27f)n++;} return n>=6; }
static float im[FW_*FH_][3]; static uint8_t ma[FW_*FH_];
static int portrait_draw(const Model*m,int chr,uint32_t*out){
  g_who=chr,g_tone=chr==9||chr==10?TONES-1:20;
  float turn=g_cam[chr].turn?g_cam[chr].turn:.055f, a=turn*6.2831853f,ca=cosf(a),sa=sinf(a),tall=m->top-m->foot,k,mid,ox=s_at.skull.o.x*ca+s_at.skull.o.z*sa,oz=s_at.skull.o.z*ca-s_at.skull.o.x*sa,hi=0,li=0; (void)tall;
  for(int i=0;i<m->nv;i++){const Vtx*v=&m->v[i]; float x=v->p[0]*ca+v->p[2]*sa-ox,y=v->p[1]-s_at.skull.o.y; if(fabsf(x)<1.3f&&y>hi)hi=y;}
  li=g_cam[chr].zoom?1/g_cam[chr].zoom:1; hi=fminf(hi,3.15f*li)+.1f; if(hi<2.5f*li)hi=2.5f*li; { float lo=-1.0f*li; k=BH/(hi-lo); mid=s_at.skull.o.y+(hi+lo)/2; }
  Gv*s=malloc(m->nv*sizeof*s); memset(gb,0,sizeof(Gb)*BW*BH);
  for(int i=0;i<m->nv;i++){const Vtx*v=&m->v[i]; float x=v->p[0]*ca+v->p[2]*sa,z=v->p[2]*ca-v->p[0]*sa,y=v->p[1]-mid,p=k*40/(40-(z-oz));
    s[i]=(Gv){BW/2+(x-ox+g_cam[chr].dx)*p,BH/2-(y+g_cam[chr].dy-(z-oz)*.02f)*p,z+y*.10f,{v->n[0]*ca+v->n[2]*sa,v->n[1],v->n[2]*ca-v->n[0]*sa},v->u,v->v};}
  for(int i=0;i<m->nr;i++){const Run*r=&m->r[i]; if(r->glass)continue; const Tex*t=r->tex>=0?&m->tex[r->tex]:NULL;
    for(int j=0;j+2<r->n;j+=r->list?3:1){const Gv*v=&s[r->first+j]; float A=(v[1].x-v[0].x)*(v[2].y-v[0].y)-(v[2].x-v[0].x)*(v[1].y-v[0].y); if(!r->both&&(!r->list&&j&1?A<0:A>0))continue; gtri(v,v+1,v+2,r,t);}}
  free(s);
  for(int e=0;g_who==14&&e<2;e++){ int x0=BW,x1=0,y0=BH,y1=0; const int half=BW*57/100;
    for(int y=0;y<BH;y++)for(int x=e?half:0;x<(e?BW:half);x++)if(gb[y*BW+x].on==2){if(x<x0)x0=x;if(x>x1)x1=x;if(y<y0)y0=y;if(y>y1)y1=y;}
    const float cx=e?x1-(x1-x0)*.62f:x0+(x1-x0)*.66f,cy=y0+(y1-y0)*.55f,rx=SS*(e?1.f:1.5f),ry=SS*1.7f;
    for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){Gb*g=&gb[y*BW+x]; const float a=(x-cx)/rx,b=(y-cy)/ry; if(g->on==2&&a*a+b*b<1)g->a[0]=g->a[1]=g->a[2]=.06f;} }
  if(s_line.on&&s_line.a>=0&&s_line.b>=0){ V3 A=s_bone_o[s_line.a],B=s_bone_o[s_line.b];
    const V3 M=mul(add(A,B),.5f),H=mul(sub(B,A),.5f*s_line.wide);
    for(int q=-60;q<=60;q++){ float f=q/60.f; V3 P=add(M,mul(H,f)); P.y+=s_line.up*f*f+(f<0?s_line.more*f*f:0); P.z+=.25f*(1-f*f);
      float x=P.x*ca+P.z*sa,z=P.z*ca-P.x*sa,y=P.y-mid,p=k*40/(40-(z-oz)); int X=BW/2+(int)((x-ox)*p),Y=BH/2-(int)((y-(z-oz)*.02f)*p); const int rr=(int)(SS*(.46f-.22f*f*f));
      for(int j=-rr;j<=rr;j++)for(int i=-rr;i<=rr;i++)if(X+i>=0&&Y+j>=0&&X+i<BW&&Y+j<BH){Gb*g=&gb[(Y+j)*BW+X+i]; if(g->on)for(int e=0;e<3;e++)g->a[e]*=.22f;} } }
  V3 L=unit((V3){-.55f,.62f,.62f}),R=unit((V3){.9f,.25f,-.35f}),Hh=unit((V3){L.x,L.y,L.z+1});
  for(int py=0;py<FH_;py++)for(int px=0;px<FW_;px++){ float sum[3]={0},on=0,full=0;
    for(int q=0;q<SS*SS;q++){ int x=px*SS+q%SS,y=py*SS+q/SS; const Gb*g=&gb[y*BW+x]; if(!g->on)continue; const float W=g->own>.5f&&lu(g)<.3f?3.2f:1; on+=W,full++;
      float ao=0; static const int8_t o[8][2]={{1,0},{-1,0},{0,1},{0,-1},{1,1},{-1,1},{1,-1},{-1,-1}};
      for(int d=0;d<8;d++)for(int f=1;f<3;f++){float e=depth(x+o[d][0]*f*9,y+o[d][1]*f*9)-g->z; if(e>.06f)ao+=cl(e*1.2f)*cl(2.2f-e*.7f);} ao=1-cl(ao/11);
      float nl=g->n[0]*L.x+g->n[1]*L.y+g->n[2]*L.z,nh=g->n[0]*Hh.x+g->n[1]*Hh.y+g->n[2]*Hh.z,rl=g->n[0]*R.x+g->n[1]*R.y+g->n[2]*R.z;
      float lum=lu(g), d=cl(nl*.72f+.30f); d=d*d*(3-2*d); d*=.25f+.75f*ao; float rim=powf(cl(rl),2)*cl(1.1f-g->n[2])*ao;
      const float warm[3]={1.05f,.80f,.72f};
      if(chr!=5&&chr!=27&&chr!=41&&lum<.2f&&g->a[2]<.3f&&hair(x,y)){                /* cabelo escuro: mechas que brilham, da raiz para a ponta */
        float X=x-BW*.5f,Y=y-BH*.62f,ph=atan2f(Y,X),ra=sqrtf(X*X+Y*Y)/BH, st=ns(ph*10+ra*5+g->n[0]*1.6f)*.72f+ns(ph*27+40+g->n[1])*.28f;
        float b=powf(cl(nh),3.f)*cl((st-.34f)*3.2f)*(.35f+.65f*ao), base=.055f+.16f*d*st+rim*.28f*st;
        const float c0[3]={.95f,.92f,.80f}; b=cl(b*1.25f);
        for(int i=0;i<3;i++){float v=base*c0[i]; v+=(.98f-v)*b*(.55f+.45f*b); sum[i]+=W*cl(v);} continue; }
      float sp=powf(cl(nh),14)*.36f*ao;
      for(int i=0;i<3;i++){ float A=g->a[i],sh=A*(.12f+.30f*A)*warm[i]+(i==2?.03f:.012f),v=sh+(A*1.16f-sh)*d; v+=(1-v)*sp+rim*.5f*(A*.6f+.15f); sum[i]+=W*cl(v);} }
    int at=py*FW_+px; ma[at]=full>=SS*SS*.5f; for(int i=0;i<3;i++)im[at][i]=on?sum[i]/on:0; }
  /* mais nitido */
  static float sh[FW_*FH_][3]; memcpy(sh,im,sizeof im);
  for(int y=1;y<FH_-1;y++)for(int x=1;x<FW_-1;x++){int at=y*FW_+x; if(!ma[at])continue; for(int i=0;i<3;i++){float b=0,w=0; for(int d=0;d<4;d++){int o=at+(d==0?1:d==1?-1:d==2?FW_:-FW_); if(ma[o])b+=sh[o][i],w++;} if(w)im[at][i]=cl(sh[at][i]+.7f*(sh[at][i]-b/w));}}
  /* paleta: k-medias */
  static float pal[NCOR][3]; int first=-1; float best=-1; static float dist[FW_*FH_];
  for(int i=0;i<FW_*FH_;i++)dist[i]=1e9f;
  for(int c=0;c<NCOR;c++){ best=-1; int b=0; for(int i=0;i<FW_*FH_;i++)if(ma[i]){ float e=c?dist[i]:1-im[i][0]-im[i][1]; if(e>best)best=e,b=i;} memcpy(pal[c],im[b],12);
    for(int i=0;i<FW_*FH_;i++){float e=0;for(int j=0;j<3;j++){float d=im[i][j]-pal[c][j];e+=d*d;} if(e<dist[i])dist[i]=e;} }
  for(int it=0;it<14;it++){ float su[NCOR][4]={{0}}; for(int i=0;i<FW_*FH_;i++)if(ma[i]){int b=0;float be=9;for(int c=0;c<NCOR;c++){float e=0;for(int j=0;j<3;j++){float d=im[i][j]-pal[c][j];e+=d*d;} if(e<be)be=e,b=c;} for(int j=0;j<3;j++)su[b][j]+=im[i][j]; su[b][3]++;} for(int c=0;c<NCOR;c++)if(su[c][3])for(int j=0;j<3;j++)pal[c][j]=su[c][j]/su[c][3]; }
  for(int c=0;c<NCOR;c++)for(int j=0;j<3;j++)pal[c][j]=roundf(pal[c][j]*31)/31;      /* cores de 15 bits */
  for(int y=0;y<FH_;y++)for(int x=0;x<FW_;x++){ int at=y*FW_+x; if(!ma[at]){out[at]=0;continue;} int ba=0,bb=0;float be=9;
    for(int p=0;p<NCOR;p++)for(int q=p;q<NCOR;q++){float e=0,f=0;for(int j=0;j<3;j++){float d=im[at][j]-(pal[p][j]+pal[q][j])/2,g=pal[p][j]-pal[q][j];e+=d*d;f+=g*g;} e+=f*(p!=q?.10f:0)+(p!=q&&f>.09f?1:0); if(e<be)be=e,ba=p,bb=q;}
    float la=pal[ba][0]+pal[ba][1]*2,lb=pal[bb][0]+pal[bb][1]*2; if(la<lb){int t=ba;ba=bb;bb=t;} const float*c=pal[(x+y)&1?ba:bb]; out[at]=0xFF000000u|(uint32_t)(c[0]*255)|(uint32_t)(c[1]*255)<<8|(uint32_t)(c[2]*255)<<16; }
  return NCOR; }
static const char *bone_name(const Rig*r,int i){static char u[33];memcpy(u,r->raw+w32(r->raw+0x24)+32*i,32);u[32]=0;return u;}
static int bone_of(const Rig*r,const char*w){ const uint32_t nb=w32(r->raw+0x10); for(uint32_t i=0;i<nb;i++)if(strstr(bone_name(r,i),w))return (int)i; return -1; }
/* pupilas: em cada branco de olho da textura do rosto, uma redonda, do lado de dentro, com um brilho */
static void pupilas(Rig*r,uint32_t cor,float raio){ Model*m=r->m; for(int f=0;f<m->ntex;f++){ Tex*t=&m->tex[f]; if(t->w!=128||t->h!=128||!mix_of(t))continue; int used=0; for(int k=0;k<m->nr;k++)used|=m->r[k].tex==f; if(!used)continue;
  static uint8_t in_[128*128]; memset(in_,0,sizeof in_); static int st[128*128];
  for(int s=0;s<128*60;s++){ if(s%128>84||in_[s])continue; 
#define WHI(p) ((p)>>24>200&&((p)&255)>205&&((p)>>8&255)>205&&((p)>>16&255)>205)
    if(!WHI(t->px[s]))continue; int n=0,q=0,x0=128,x1=0,y0=128,y1=0; st[n++]=s,in_[s]=1; while(q<n){int p=st[q++],x=p%128,y=p/128; if(x<x0)x0=x; if(x>x1)x1=x; if(y<y0)y0=y; if(y>y1)y1=y; const int d[4]={1,-1,128,-128}; for(int k=0;k<4;k++){int o=p+d[k]; if(o<0||o>=128*64||in_[o]||!WHI(t->px[o]))continue; in_[o]=1,st[n++]=o;}}
    if(n<40||n>300||x1-x0<9||y1>50)continue;
    const int left=(x0+x1)/2<42; const float cx=left?x0+(x1-x0)*.62f:x1-(x1-x0)*.62f,cy=y0+(y1-y0)*.60f;
    for(int k=0;k<n;k++){int x=st[k]%128,y=st[k]/128; float e=(x-cx)*(x-cx)+(y-cy)*(y-cy)*.7f; if(e<raio*raio)t->px[st[k]]=cor|0xFF000000u;}
  } } }

/* his mouth shut, the teeth out of sight behind a plain line */
static void portrait_pose(const Rig *r) {
    const int jaw = bone_of(r, "M_JAW"), low = bone_of(r, "M_DTEETH"), up = bone_of(r, "M_UTEETH");
    memset(s_face_on, 0, sizeof s_face_on), memset(s_face_t, 0, sizeof s_face_t);
    for (int i = 0; i < NODES; i++) s_face_q[i] = (Quat){0, 0, 0, 1};
    if (jaw >= 0) s_face_on[jaw] = 1, s_face_q[jaw] = about((V3){1, 0, 0}, -4);
    if (low >= 0) s_face_on[low] = 1, s_face_t[low] = (V3){0, 0, -.5f};
    if (up >= 0) s_face_on[up] = 1, s_face_t[up] = (V3){0, 0, -.5f};
    s_line.on = 1, s_line.up = s_line.more = 0, s_line.wide = 1.25f, s_line.a = bone_of(r, "M_RMOUTH2"), s_line.b = bone_of(r, "M_LMOUTH2");
}
static int portrait(int chr, uint32_t *out) {
    Rig r = {0};
    int ok = 0;
    if (!(gb = malloc(sizeof(Gb) * BW * BH))) return 0;
    if (rig_load(&r, 0, chr << 4 | (chr == 28 ? 2 : chr == 23 ? 3 : 0), 1)) {       /* (Cell and Frieza as everybody knows them) */
        portrait_pose(&r);
        if (rig_pose(&r, -1)) mix_of(NULL), pupilas(&r, 0x101010, 3.4f), portrait_draw(r.m, chr, out), ok = 1;
        memset(s_face_on, 0, sizeof s_face_on);
    }
    rig_free(&r);
    free(gb), gb = NULL;
    return ok;
}
