#ifdef ESP32

#include "WallpaperPage.h"

namespace mishmesh {

// Everything inline: the phone may be on a LAN with no internet. Each
// orientation keeps its own framing (pan, and zoom from cover upward) and is
// rendered at the panel's size, then packed as raw RGB565 high byte first
// (wallPack) with the 4x4 ordered dither the device uses. The shade, clock
// and dock drawn over the editor mirror Home (shadeWallpaper's profile) and
// are never uploaded.
const char WALLPAPER_PAGE[] = R"HTML(<!doctype html>
<html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Wallpaper</title>
<style>
*{box-sizing:border-box}
body{font:16px system-ui,sans-serif;margin:0 auto;padding:20px 16px;max-width:560px;background:#0b0f17;color:#e8ecf2}
h1{font-size:22px;margin:0 0 6px}
p{margin:0 0 20px;color:#9aa4b2}
.btn{display:block;width:100%;padding:16px;font:600 17px system-ui,sans-serif;border:0;border-radius:12px;text-align:center;background:#2f7de1;color:#fff;cursor:pointer}
.btn:disabled{opacity:.4}
.alt{background:#1e2633;color:#e8ecf2;padding:12px;font-size:15px}
input[type=file]{display:none}
#ed{display:none}
.seg{display:flex;background:#1e2633;border-radius:12px;padding:4px;margin-bottom:14px}
.seg button{flex:1;padding:12px;border:0;border-radius:9px;background:none;color:#9aa4b2;font:600 15px system-ui,sans-serif}
.seg .on{background:#2f7de1;color:#fff}
#fr{position:relative;margin:0 auto;border-radius:10px;overflow:hidden;touch-action:none;background:#000;cursor:grab}
#fr canvas{display:block;width:100%;height:100%}
#ov{position:absolute;inset:0;pointer-events:none;background:linear-gradient(rgba(0,0,0,.28),rgba(0,0,0,0) 45%,rgba(0,0,0,0) 65%,rgba(0,0,0,.3))}
#ck{position:absolute;left:5%;top:9%;color:rgba(255,255,255,.75);font-weight:500;line-height:1}
#dk{position:absolute;left:0;right:0;bottom:5%;display:flex;justify-content:space-evenly}
#dk i{background:rgba(255,255,255,.3);border-radius:28%}
.row{display:flex;align-items:center;gap:12px;margin:16px 0}
.row input{flex:1;height:32px}
.row button{width:auto;padding:10px 16px}
#s{margin-top:14px;min-height:1.4em;text-align:center}
.err{color:#ff7070}
</style></head><body>
<h1>Wallpaper</h1>
<p>Pick a photo, frame it, and send it to the device.</p>
<label class="btn" id="pick">Choose image<input type="file" id="f" accept="image/*"></label>
<div id="ed">
<div class="seg"><button id="bl" class="on">Landscape</button><button id="bp">Portrait</button></div>
<div id="fr"><canvas id="c"></canvas><div id="ov"><div id="ck">12:34</div><div id="dk"><i></i><i></i><i></i><i></i></div></div></div>
<div class="row"><input type="range" id="z" min="100" max="800" value="100"><button class="btn alt" id="rs">Reset</button></div>
<button class="btn" id="go">Set wallpaper</button>
<label class="btn alt" style="margin-top:10px">Choose another image<input type="file" id="f2" accept="image/*"></label>
</div>
<div id="s"></div>
<script>
var $=function(i){return document.getElementById(i)},s=$('s'),fr=$('fr'),cv=$('c'),zs=$('z');
var B=[0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5];
var SZ={l:[320,240],p:[240,320]},img=null,iw=0,ih=0,o='l',st={},pts={},pinch=null;
function say(t,e){s.textContent=t;s.className=e?'err':''}
function fresh(){return{z:1,x:iw/2,y:ih/2}}
// Keeps the frame covered: the shown half-size in image pixels is fixed by
// zoom and aspect, and the center may not come closer to an edge than that.
function clamp(k){
  var q=st[k],w=SZ[k][0],h=SZ[k][1],c=Math.max(w/iw,h/ih)*q.z,hw=w/2/c,hh=h/2/c;
  q.z=Math.min(8,Math.max(1,q.z));
  q.x=Math.min(iw-hw,Math.max(hw,q.x));q.y=Math.min(ih-hh,Math.max(hh,q.y));
}
function render(x,k,w,h){
  var q=st[k],c=Math.max(w/iw,h/ih)*q.z;
  x.fillStyle='#000';x.fillRect(0,0,w,h);
  x.imageSmoothingQuality='high';
  x.drawImage(img,w/2-q.x*c,h/2-q.y*c,iw*c,ih*c);
}
function layout(){
  var a=SZ[o],avail=document.body.clientWidth-32,w=a[0]>a[1]?avail:Math.min(avail,innerHeight*.6*.75);
  w=Math.floor(w);var h=Math.round(w*a[1]/a[0]),r=devicePixelRatio||1;
  fr.style.width=w+'px';fr.style.height=h+'px';
  cv.width=Math.round(w*r);cv.height=Math.round(h*r);
  $('ck').style.fontSize=w*(a[0]>a[1]?.15:.2)+'px';
  var d=Math.round(w*(a[0]>a[1]?.15:.2));
  [].forEach.call($('dk').children,function(e){e.style.width=e.style.height=d+'px'});
  draw();
}
function draw(){if(img){clamp(o);render(cv.getContext('2d'),o,cv.width,cv.height);zs.value=Math.round(st[o].z*100)}}
function show(k){o=k;$('bl').className=k=='l'?'on':'';$('bp').className=k=='p'?'on':'';layout()}
function load(file){
  if(!file)return;
  var done=function(b,w,h){img=b;iw=w;ih=h;st={l:fresh(),p:fresh()};$('pick').style.display='none';$('ed').style.display='block';say('');show(o)};
  var bad=function(){say('The browser cannot open this file as a picture.',1)};
  if(window.createImageBitmap)createImageBitmap(file,{imageOrientation:'from-image'}).then(function(b){done(b,b.width,b.height)},viaImg);
  else viaImg();
  function viaImg(){var i=new Image();i.onload=function(){done(i,i.naturalWidth,i.naturalHeight)};i.onerror=bad;i.src=URL.createObjectURL(file)}
}
$('f').onchange=function(){load(this.files[0])};
$('f2').onchange=function(){load(this.files[0])};
$('bl').onclick=function(){show('l')};$('bp').onclick=function(){show('p')};
$('rs').onclick=function(){st[o]=fresh();draw()};
zs.oninput=function(){st[o].z=zs.value/100;draw()};
// One finger pans; two pinch the zoom around the frame's center.
fr.onpointerdown=function(e){fr.setPointerCapture(e.pointerId);pts[e.pointerId]=[e.clientX,e.clientY];pinch=null};
fr.onpointermove=function(e){
  var p=pts[e.pointerId];if(!p||!img)return;
  var ids=Object.keys(pts),q=st[o];
  if(ids.length==1){
    var c=Math.max(fr.clientWidth/iw,fr.clientHeight/ih)*q.z;
    q.x-=(e.clientX-p[0])/c;q.y-=(e.clientY-p[1])/c;
  }
  pts[e.pointerId]=[e.clientX,e.clientY];
  if(ids.length==2){
    var a=pts[ids[0]],b=pts[ids[1]],d=Math.hypot(a[0]-b[0],a[1]-b[1]);
    if(!pinch)pinch={d:d,z:q.z};else q.z=pinch.z*d/pinch.d;
  }
  draw();
};
fr.onpointerup=fr.onpointercancel=function(e){delete pts[e.pointerId];pinch=null};
addEventListener('resize',function(){if(img)layout()});
function pack(c){
  var w=c.width,h=c.height,d=c.getContext('2d').getImageData(0,0,w,h).data,out=new Uint8Array(w*h*2);
  for(var y=0,i=0,j=0;y<h;y++)for(var x=0;x<w;x++,i+=4,j+=2){
    var t=(B[(y&3)*4+(x&3)]+.5)/16;
    var r=Math.min(31,d[i]*31/255+t|0),g=Math.min(63,d[i+1]*63/255+t|0),u=Math.min(31,d[i+2]*31/255+t|0);
    var v=r<<11|g<<5|u;out[j]=v>>8;out[j+1]=v&255;
  }
  return out;
}
function send(k){
  var c=document.createElement('canvas');c.width=SZ[k][0];c.height=SZ[k][1];
  clamp(k);render(c.getContext('2d'),k,c.width,c.height);
  return fetch('/upload?o='+k,{method:'POST',headers:{'Content-Type':'application/octet-stream'},body:pack(c)})
    .then(function(r){return r.text().then(function(t){if(!r.ok)throw Error(t||'HTTP '+r.status);return t})});
}
$('go').onclick=function(){
  var b=this;b.disabled=true;say('Sending landscape...');
  send('l').then(function(){say('Sending portrait...');return send('p')})
    .then(function(t){say(t)})
    .catch(function(e){say(e instanceof TypeError?'Could not reach the device. Is its upload screen still open?':e.message,1)})
    .then(function(){b.disabled=false});
};
</script></body></html>
)HTML";

const unsigned WALLPAPER_PAGE_LEN = sizeof(WALLPAPER_PAGE) - 1;

}  // namespace mishmesh

#endif
