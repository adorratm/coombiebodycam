// ZombieGen: noise + uv rasteriser. gcc -O3 -march=native -ffast-math -fopenmp -shared -fPIC zn.c -o zn.so -lm
#include <math.h>
#include <stdint.h>
static inline uint32_t h3(int x,int y,int z,uint32_t s){uint32_t h=s+(uint32_t)x*374761393u+(uint32_t)y*668265263u+(uint32_t)z*2147483647u*0u+(uint32_t)z*1274126177u;h=(h^(h>>13))*1103515245u;h^=h>>16;h*=2654435761u;return h^(h>>15);}
static inline float g(uint32_t h,float x,float y,float z){h&=15;float u=h<8?x:y,v=h<4?y:(h==12||h==14?x:z);return ((h&1)?-u:u)+((h&2)?-v:v);}
static inline float f5(float t){return t*t*t*(t*(t*6-15)+10);}
static inline float mix(float a,float b,float t){return a+(b-a)*t;}
static float per(float x,float y,float z,uint32_t s){int X=(int)floorf(x),Y=(int)floorf(y),Z=(int)floorf(z);x-=X;y-=Y;z-=Z;float u=f5(x),v=f5(y),w=f5(z);
#define G(i,j,k) g(h3(X+i,Y+j,Z+k,s),x-i,y-j,z-k)
return mix(mix(mix(G(0,0,0),G(1,0,0),u),mix(G(0,1,0),G(1,1,0),u),v),mix(mix(G(0,0,1),G(1,0,1),u),mix(G(0,1,1),G(1,1,1),u),v),w);}
void fbm(const float*p,int n,float fx,float fy,float fz,int oct,uint32_t seed,int mode,float*o){
#pragma omp parallel for schedule(static,4096)
for(int i=0;i<n;i++){float x=p[3*i]*fx,y=p[3*i+1]*fy,z=p[3*i+2]*fz,a=1,s=0,t=0;for(int k=0;k<oct;k++){float v=per(x,y,z,seed+k*101u);if(mode==1)v=1-2*fabsf(v)*1.6f;s+=a*v;t+=a;a*=.5f;x=x*2.03f+11.7f;y=y*2.03f+5.3f;z=z*2.03f+7.9f;}o[i]=s/t;}}
void worley(const float*p,int n,float f,uint32_t seed,float*f1,float*f2,float*id){
#pragma omp parallel for schedule(static,4096)
for(int i=0;i<n;i++){float x=p[3*i]*f,y=p[3*i+1]*f,z=p[3*i+2]*f;int X=(int)floorf(x),Y=(int)floorf(y),Z=(int)floorf(z);float a=9,b=9,d=0;
for(int k=-1;k<2;k++)for(int j=-1;j<2;j++)for(int q=-1;q<2;q++){uint32_t h=h3(X+q,Y+j,Z+k,seed),h2=h*2654435761u,h4=h2*2246822519u+13u;h2^=h2>>14;h4^=h4>>13;
float dx=X+q+(h&0xffff)/65535.f-x,dy=Y+j+(h2&0xffff)/65535.f-y,dz=Z+k+(h4&0xffff)/65535.f-z;float r=dx*dx+dy*dy+dz*dz;if(r<a){b=a;a=r;d=(h>>16)/65535.f;}else if(r<b)b=r;}
f1[i]=sqrtf(a);f2[i]=sqrtf(b);id[i]=d;}}
// uv in pixels, attr per corner (na floats), img (h,w,na), cov (h,w) int32 = tri id+1
void raster(const float*uv,const float*at,int nt,int na,int w,int h,float*img,int32_t*cov){
for(int t=0;t<nt;t++){const float*u=uv+6*t;float x0=u[0],y0=u[1],x1=u[2],y1=u[3],x2=u[4],y2=u[5];float A=(x1-x0)*(y2-y0)-(x2-x0)*(y1-y0);if(fabsf(A)<1e-9f)continue;
float lx=fminf(x0,fminf(x1,x2)),hx=fmaxf(x0,fmaxf(x1,x2)),ly=fminf(y0,fminf(y1,y2)),hy=fmaxf(y0,fmaxf(y1,y2));
int X0=(int)floorf(lx-1),X1=(int)ceilf(hx+1),Y0=(int)floorf(ly-1),Y1=(int)ceilf(hy+1);if(X0<0)X0=0;if(Y0<0)Y0=0;if(X1>w-1)X1=w-1;if(Y1>h-1)Y1=h-1;
for(int y=Y0;y<=Y1;y++)for(int x=X0;x<=X1;x++){float px=x+.5f,py=y+.5f;float b=((px-x0)*(y2-y0)-(x2-x0)*(py-y0))/A,c=((x1-x0)*(py-y0)-(px-x0)*(y1-y0))/A,a=1-b-c;if(a<-1e-4f||b<-1e-4f||c<-1e-4f)continue;
long i=(long)y*w+x;cov[i]=t+1;for(int k=0;k<na;k++)img[i*na+k]=a*at[(3*t)*na+k]+b*at[(3*t+1)*na+k]+c*at[(3*t+2)*na+k];}}}
// push colours outwards over the seams, n passes
void dilate(float*img,uint8_t*m,int w,int h,int c,int n){extern void*malloc(unsigned long);extern void free(void*);uint8_t*q=malloc((long)w*h);
for(int k=0;k<n;k++){for(long i=0;i<(long)w*h;i++)q[i]=m[i];
#pragma omp parallel for
for(int y=0;y<h;y++)for(int x=0;x<w;x++){long i=(long)y*w+x;if(q[i])continue;float s[8]={0};int t=0;for(int j=-1;j<2;j++)for(int l=-1;l<2;l++){int Y=y+j,X=x+l;if(X<0||Y<0||X>=w||Y>=h)continue;long u=(long)Y*w+X;if(q[u]){for(int a=0;a<c;a++)s[a]+=img[u*c+a];t++;}}
if(t){for(int a=0;a<c;a++)img[i*c+a]=s[a]/t;m[i]=1;}}}
free(q);}
