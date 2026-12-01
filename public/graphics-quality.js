export class AdaptiveResolution {
  constructor(baseRatio) {
    this.baseRatio=Number.isFinite(baseRatio)&&baseRatio>0?baseRatio:1;
    this.scales=[1,.85,.7,.55];
    this.level=0;
    this.resetSamples();
  }
  get ratio(){return this.baseRatio*this.scales[this.level]}
  resetSamples(){this.elapsed=0;this.frames=0;this.slowWindows=0;this.fastWindows=0;this.frameMs=null}
  sample(ms){
    if(!Number.isFinite(ms)||ms<=0||ms>250){this.resetSamples();return false}
    this.elapsed+=ms;this.frames++;
    if(this.elapsed<1500||this.frames<20)return false;
    this.frameMs=this.elapsed/this.frames;this.elapsed=0;this.frames=0;
    this.slowWindows=this.frameMs>24?this.slowWindows+1:0;
    this.fastWindows=this.frameMs<18?this.fastWindows+1:0;
    const previous=this.level;
    if(this.slowWindows>=2&&this.level<this.scales.length-1)this.level++;
    else if(this.fastWindows>=4&&this.level>0)this.level--;
    if(previous!==this.level){this.slowWindows=0;this.fastWindows=0;return true}
    return false;
  }
}
