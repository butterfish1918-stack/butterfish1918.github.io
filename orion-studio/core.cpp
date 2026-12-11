// ORION portable DSP proof of concept. No allocation, I/O or platform dependencies.
extern "C" {
static float buf[4096];
static float absf(float x){return x<0?-x:x;}
static float sine(float p){float x=p*2-1;float y=4*x*(1-absf(x));return 0.225f*(y*absf(y)-y)+y;}
static float wrap(float x){return x-(int)x;}
float* audio_buffer(){return buf;}
void render(int n, int wave, float frequency, float rate, float cutoff, float fm, float detune){
 if(n<0||n>4096||rate<=0)return;
 float phase=0,mod=0,phase2=0,lp=0,lp2=0;unsigned noise=0x5a17u;
 float alpha=cutoff/(cutoff+rate*0.15915494f);if(alpha<0)alpha=0;if(alpha>1)alpha=1;
 for(int i=0;i<n;i++){
  phase=wrap(phase+frequency/rate);mod=wrap(mod+frequency*2/rate);phase2=wrap(phase2+frequency*detune/rate);
  float x=0;
  switch(wave){case 0:x=sine(phase);break;case 1:x=2*phase-1;break;case 2:x=phase<0.5f?1:-1;break;case 3:x=1-4*absf(phase-0.5f);break;case 4:x=sine(wrap(phase+fm*sine(mod)+8));break;case 5:x=(2*phase-1+2*phase2-1)*0.5f;break;case 6:noise=noise*1664525u+1013904223u;x=(float)(noise>>8)/8388608.0f-1;break;default:x=sine(phase);}
  lp+=alpha*(x-lp);lp2+=alpha*(lp-lp2);buf[i]=lp2*0.8f;
 }
}
}
