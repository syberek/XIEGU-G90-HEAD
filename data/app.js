'use strict';

const $ = id => document.getElementById(id);
const clamp = (v, a, b) => Math.max(a, Math.min(b, v));
const previewMode = new URLSearchParams(location.search).get('preview') === '1';
const bands = [
  ['160m',1900000],['80m',3700000],['60m',5357000],['40m',7100000],
  ['30m',10120000],['20m',14200000],['17m',18100000],['15m',21200000],
  ['12m',24900000],['11m',27185000],['10m',28400000],['6m',50100000]
];
const modes = ['LSB','L-D','USB','U-D','CW','CWR','AM','NFM'];
const frontEnds = [[0,'IPO'],[1,'PRE'],[2,'ATT']];
const agcModes = [[0,'OFF'],[1,'FAST'],[2,'SLOW'],[3,'AUTO']];
const state = {
  ws:null,status:null,retry:0,lastSeq:0,lastCenter:0,txAction:null,keepalive:null,
  palette:localStorage.getItem('g90Palette') || 'factory',waterfallLow:16,waterfallHigh:40,
  fftSmooth:null,waterfallRows:[],meter:null,hardwareDirty:false,pendingHardware:null,
  previewTimer:null,deckTab:localStorage.getItem('g90DeckTab') || 'filter',deckCollapsed:localStorage.getItem('g90DeckCollapsed')==='1'
};
const spec = $('spectrum'), sctx = spec.getContext('2d');
const fall = $('waterfall'), fctx = fall.getContext('2d',{alpha:false});

function svgBadge(el, online, label) {
  el.classList.toggle('online', online);
  el.classList.toggle('offline', !online);
  el.innerHTML = `<i></i>${label}`;
}
function toast(text) {
  document.querySelector('.toast')?.remove();
  const el = document.createElement('div'); el.className = 'toast'; el.textContent = text;
  document.body.appendChild(el); setTimeout(() => el.remove(), 3200);
}
function formatFreq(hz) { return Math.round(hz).toString().replace(/\B(?=(\d{3})+(?!\d))/g,'.'); }
function formatFreqMarkup(hz) {
  const formatted=formatFreq(hz), split=formatted.lastIndexOf('.');
  if(split<0)return `<span class="freq-major">${formatted}</span>`;
  return `<span class="freq-major">${formatted.slice(0,split)}</span><span class="freq-minor">${formatted.slice(split)}</span>`;
}
function parseFrequency(text) {
  const v = text.trim().toLowerCase().replace(/\s/g,'').replace(',','.');
  if (v.endsWith('mhz')) return Math.round(parseFloat(v) * 1e6);
  if (v.endsWith('khz')) return Math.round(parseFloat(v) * 1e3);
  const plain = v.replace(/hz$/,'');
  if (/^\d{1,2}(\.\d+)?$/.test(plain)) return Math.round(parseFloat(plain) * 1e6);
  const n = Number(plain.replace(/\.(?=\d{3}(?:\.|$))/g,''));
  return n < 1000 ? Math.round(n * 1e6) : Math.round(n);
}
function debounce(fn, ms=120) { let timer; return (...args) => { clearTimeout(timer); timer=setTimeout(()=>fn(...args),ms); }; }
function rangePaint(el) {
  const min=Number(el.min)||0,max=Number(el.max)||100,value=Number(el.value);
  el.style.setProperty('--fill',`${clamp((value-min)/(max-min||1)*100,0,100)}%`);
}
function rotaryPaint(input,knobId) {
  const min=Number(input.min)||0,max=Number(input.max)||100,value=Number(input.value),t=clamp((value-min)/(max-min||1),0,1);
  $(knobId).style.transform=`rotate(${-135+t*270}deg)`;
}
function syncRange(id,value,output,format=v=>v) {
  const el=$(id); if(document.activeElement!==el) el.value=value;
  $(output).value=format(el.value); rangePaint(el);
  if(id==='volumeCtl')rotaryPaint(el,'volumeKnob');
  if(id==='sql')rotaryPaint(el,'sqlKnob');
}
function bandFor(hz) {
  const ranges=[['160 m',1800000,2000000],['80 m',3500000,4000000],['60 m',5250000,5450000],['40 m',7000000,7300000],['30 m',10100000,10150000],['20 m',14000000,14350000],['17 m',18068000,18168000],['15 m',21000000,21450000],['12 m',24890000,24990000],['11 m',26000000,28000000],['10 m',28000000,29700000],['6 m',50000000,54000000]];
  return ranges.find(x=>hz>=x[1]&&hz<=x[2])?.[0] || `${(hz/1e6).toFixed(1)} MHz`;
}

function send(command) {
  if (previewMode) return applyPreviewCommand(command);
  if (!state.ws || state.ws.readyState !== WebSocket.OPEN) { toast('Brak połączenia WebSocket'); return false; }
  state.ws.send(JSON.stringify(command)); return true;
}
function connect() {
  if (previewMode) { startPreview(); return; }
  const proto = location.protocol === 'https:' ? 'wss:' : 'ws:';
  const ws = new WebSocket(`${proto}//${location.host}/ws`); ws.binaryType='arraybuffer'; state.ws=ws;
  ws.onopen=()=>{state.retry=0;svgBadge($('wsBadge'),true,'WEB');$('footerState').textContent='WebSocket online'};
  ws.onclose=()=>{stopTx(false);svgBadge($('wsBadge'),false,'WEB');$('footerState').textContent='offline';setTimeout(connect,Math.min(8000,800*Math.pow(1.6,state.retry++)))};
  ws.onerror=()=>ws.close();
  ws.onmessage=e=>{if(typeof e.data==='string'){let msg;try{msg=JSON.parse(e.data)}catch{return}if(msg.type==='status')applyStatus(msg);else if(msg.ok===false)toast(msg.error||'Polecenie odrzucone');else if(msg.message&&msg.message!=='ok')toast(msg.message)}else parseFft(e.data)};
}

function applyStatus(s) {
  state.status=s; svgBadge($('baseBadge'),!!s.base,'G90'); $('profileBadge').textContent=`FW ${s.profile||'—'}`; $('demoBadge').hidden=!s.demo;
  const rawWarning=s.warning||'';
  const warning=s.base&&rawWarning.toLowerCase().includes('utrata lacza base')?'':rawWarning;
  $('warning').textContent=warning; $('warning').hidden=!warning;
  const activeB=s.activeVfo==='B'||s.activeVfoB===true;
  $('vfoToggle').textContent=`VFO ${activeB?'B':'A'}`; $('vfoToggle').classList.add('active');
  $('splitToggle').classList.toggle('active',!!s.splitEnabled); $('lockToggle').classList.toggle('active',!!s.panelLocked);
  $('frequency').innerHTML=formatFreqMarkup(s.freq); $('modeLabel').textContent=s.mode; $('bandLabel').textContent=bandFor(s.freq);
  $('standbyVfo').textContent=`VFO ${activeB?'A':'B'}`; $('standbyFrequency').textContent=formatFreq(activeB?s.freqA:s.freqB); $('standbyMode').textContent=activeB?s.modeA:s.modeB;
  $('modes').querySelectorAll('button').forEach(b=>b.classList.toggle('active',b.dataset.value===s.mode));
  $('bands').querySelectorAll('button').forEach(b=>b.classList.toggle('active',bandFor(Number(b.dataset.hz))===bandFor(s.freq)));
  $('attButtons').querySelectorAll('button').forEach(b=>b.classList.toggle('active',Number(b.dataset.value)===Number(s.att)));
  $('agcButtons').querySelectorAll('button').forEach(b=>b.classList.toggle('active',Number(b.dataset.value)===Number(s.agc)));
  syncRange('volumeCtl',s.volume,'volumeOut'); syncRange('sql',s.sql,'sqlOut');
  syncRange('rfPower',s.rfPower,'rfPowerOut',v=>`${v} W`); syncRange('micGain',s.micGain,'micGainOut');
  syncRange('rfGain',s.rfGain??15,'rfGainOut',v=>`${v}%`);
  syncRange('nbLevel',s.nbLevel??3,'nbLevelOut'); syncRange('nbWidth',s.nbWidth??3,'nbWidthOut');
  syncRange('rit',s.ritHz??0,'ritOut',v=>`${Number(v)>=0?'+':''}${v} Hz`);
  syncRange('swrThreshold',s.swrThresholdRaw??1,'swrThresholdOut',v=>(1.8+Number(v)*.2).toFixed(1));
  syncRange('cwSpeed',s.cwWpm??10,'cwSpeedOut',v=>`${v} WPM`);
  syncRange('cwQskTime',s.cwQskTimeRaw??2,'cwQskTimeOut',v=>`${Number(v)*100} ms`);
  syncRange('cwRatio',s.cwRatioRaw??0,'cwRatioOut',v=>`1:${(2+Number(v)/10).toFixed(1)}`);
  syncRange('auxIn',s.auxInVolume??8,'auxInOut'); syncRange('auxOut',s.auxOutVolume??9,'auxOutOut');
  syncRange('filterLow',s.filterLow,'filterLowOut',v=>`${v} Hz`); syncRange('filterHigh',s.filterHigh,'filterHighOut',v=>`${v} Hz`);
  $('filterWidth').textContent=`${Math.max(0,(Number(s.filterHigh)-Number(s.filterLow))/1000).toFixed(1)} kHz`;
  $('passbandLow').textContent=s.filterLow; $('passbandHigh').textContent=s.filterHigh; updateFilterOverlay(s.filterLow,s.filterHigh,s.mode);
  $('noiseBlanker').classList.toggle('active',!!s.noiseBlankerEnabled); $('compressor').classList.toggle('active',!!s.compressorEnabled);
  $('nbDrawerToggle').classList.toggle('active',!!s.noiseBlankerEnabled); $('nbDrawerToggle').textContent=s.noiseBlankerEnabled?'NB ON':'NB OFF';
  $('cwQsk').classList.toggle('active',!!s.cwQskEnabled); $('cwQsk').textContent=s.cwQskEnabled?'QSK ON':'QSK OFF';
  $('cwModeB').classList.toggle('active',!!s.cwModeB); $('cwModeB').textContent=`IAMBIC ${s.cwModeB?'B':'A'}`;
  $('cwDisplay').classList.toggle('active',!!s.cwDisplayEnabled); $('cwDisplay').textContent=s.cwDisplayEnabled?'CW DEC ON':'CW DEC OFF'; $('cwDecodeText').textContent=(s.cwDisplayEnabled&&s.cwText)?s.cwText:'-';
  $('beep').classList.toggle('active',!!s.beepEnabled); $('beep').textContent=s.beepEnabled?'BEEP ON':'BEEP OFF';
  if(document.activeElement!==$('cwKeyerMode'))$('cwKeyerMode').value=String(s.cwKeyerMode??1);
  $('drawerState').textContent=s.base?'G90 LIVE':'G90 OFFLINE'; $('drawerState').classList.toggle('offline',!s.base);
  $('tunerPath').classList.toggle('active',!!s.tunerEnabled); $('tunerPath').querySelector('strong').textContent=s.tunerEnabled?'ATU · W TORZE':'BYPASS · SAMA ANTENA';

  const low=Number(s.waterfallLow??state.waterfallLow),high=Number(s.waterfallHigh??state.waterfallHigh);
  if(Number.isFinite(low)&&Number.isFinite(high)&&high>=low+6){state.waterfallLow=low;state.waterfallHigh=high;updateWaterfallControls(false)}

  const dbm=s.base?clamp(Number(s.sMeter??-127),-127,-13):-127;
  state.meter=state.meter===null?dbm:state.meter+(dbm-state.meter)*(dbm>state.meter?.55:.14);
  const meter=state.meter<=-73?clamp((state.meter+127)/54*70,0,70):70+clamp((state.meter+73)/60*30,0,30);
  const sNumber=clamp(Math.round((state.meter+127)/6),0,9),sLabel=state.meter<=-73?`S${sNumber}`:`S9+${Math.round(state.meter+73)}`;
  $('meterBar').style.width=`${meter}%`; $('signalNeedle').style.left=`${meter}%`; $('sValue').textContent=`${sLabel} · ${Math.round(state.meter)} dBm`;
  const tx=!!s.ptt||!!s.tune,powerW=Number(s.powerW??Number(s.po)/10)||0,rawSwr=Number(s.swr),swrValid=tx&&s.base&&rawSwr>=10,swr=swrValid?clamp(rawSwr/10,1,25.5):1;
  document.body.classList.toggle('tx-active',tx);
  $('voltage').textContent=`${Number(s.voltage||0).toFixed(1)} V`; $('power').textContent=`${powerW.toFixed(1)} W`; $('swr').textContent=swrValid?swr.toFixed(1):'—'; $('alc').textContent=s.alc??'—';
  $('powerBar').style.width=`${clamp(powerW/20*100,0,100)}%`; $('swrBar').style.width=`${swrValid?clamp((swr-1)/4*100,0,100):0}%`; $('alcBar').style.width=`${clamp(Number(s.alc||0)/255*100,0,100)}%`; $('antennaState').textContent=s.tunerEnabled?'ATU':'BYPASS';
  $('headFrames').textContent=s.headFrames??0; $('bodyOk').textContent=s.bodyOk??0; $('bodyBad').textContent=s.bodyBad??0; $('resyncDrops').textContent=s.resyncDrops??0;
  $('profile').value=s.profile; $('demoMode').checked=!!s.demo; $('step').value=String(s.tuneStep||1000);
  if(state.pendingHardware&&s.uartRx===state.pendingHardware.rx&&s.uartTx===state.pendingHardware.tx&&s.tftPolicy===state.pendingHardware.policy&&s.brightness===state.pendingHardware.brightness&&s.colorTheme===state.pendingHardware.theme)state.pendingHardware=null;
  if(!state.hardwareDirty&&!state.pendingHardware){$('uartRx').value=String(s.uartRx);$('uartTx').value=String(s.uartTx);$('tftPolicy').value=String(s.tftPolicy);syncRange('brightness',s.brightness,'brightnessOut');$('colorTheme').value=String(s.colorTheme||0)}
  if(document.activeElement!==$('staSsid'))$('staSsid').value=s.staSsid||'';
  const ready=!!s.base&&!s.demo&&!previewMode; $('ptt').disabled=!ready; $('tune').disabled=!ready;
  $('ptt').classList.toggle('transmitting',!!s.ptt); $('tune').classList.toggle('transmitting',!!s.tune); $('txState').classList.toggle('tx',tx);
  $('ptt').textContent=s.ptt?'NADAWANIE · PUŚĆ':'PTT · TRZYMAJ'; $('tune').textContent=s.tune?'STROJENIE…':'TUNE / ATU'; $('txState').textContent=s.tune?'TUNE':s.ptt?'TX':'RX';
  if(state.txAction==='ptt'&&!s.ptt)stopTx(false); if(state.txAction==='atu'&&!s.tune)stopTx(false);
}

function reproject(values,deltaHz,fallback){
  if(!values||!deltaHz)return values;const out=new Float32Array(values.length),shift=deltaHz*(values.length-1)/48000;
  for(let i=0;i<values.length;i++){const source=i+shift;if(source>=0&&source<=values.length-1){const l=Math.floor(source),r=Math.min(values.length-1,l+1),f=source-l;out[i]=values[l]+(values[r]-values[l])*f}else out[i]=fallback[i]}
  return out;
}
function suppressCenterSpur(db){
  // The G90 can expose a narrow DC/LO spur between bins 79 and 80. Without
  // this display-only correction, the three-bin smoothing makes a permanent
  // hill at the VFO centre. Only an isolated spike is replaced; broad signals
  // are intentionally preserved.
  const l=db.length/2-1,r=db.length/2;
  const left=(db[l-3]+db[l-2]+db[l-1])/3;
  const right=(db[r+1]+db[r+2]+db[r+3])/3;
  if(Math.abs(left-right)<3&&Math.max(db[l],db[r])-Math.max(left,right)>6){
    const replacement=(db[l-1]+db[r+1])/2;db[l]=replacement;db[r]=replacement;
  }
}
function parseFft(buffer) {
  const v=new DataView(buffer);if(v.byteLength!==340||v.getUint8(0)!==71||v.getUint8(1)!==57||v.getUint8(2)!==48||v.getUint8(3)!==70)return;
  const bins=v.getUint16(6,true);if(bins!==160)return;const seq=v.getUint32(8,true),center=v.getUint32(16,true),db=new Float32Array(bins),spatial=new Float32Array(bins);
  for(let i=0;i<bins;i++)db[i]=20*Math.log10(Math.max(1,v.getUint16(20+i*2,true)));
  suppressCenterSpur(db);
  for(let i=0;i<bins;i++)spatial[i]=(db[Math.max(0,i-1)]+db[i]*2+db[Math.min(bins-1,i+1)])/4;
  const delta=center-state.lastCenter,reset=!state.fftSmooth||!state.lastCenter||Math.abs(delta)>=24000;
  if(reset)state.fftSmooth=new Float32Array(spatial);else{if(delta)state.fftSmooth=reproject(state.fftSmooth,delta,spatial);for(let i=0;i<bins;i++){const alpha=spatial[i]>state.fftSmooth[i]?.58:.20;state.fftSmooth[i]+=(spatial[i]-state.fftSmooth[i])*alpha}}
  state.lastSeq=seq;state.lastCenter=center;$('fftInfo').textContent='LIVE';drawSpectrum(state.fftSmooth,center);pushWaterfall(state.fftSmooth,center,!!delta);
}
function normalized(value){const t=clamp((value-state.waterfallLow)/(state.waterfallHigh-state.waterfallLow),0,1);return Math.pow(t,1.35)}
function barNormalized(value){return clamp((value-state.waterfallLow)/(state.waterfallHigh-state.waterfallLow),0,1)}
function drawSpectrum(a,center){
  const w=spec.width,h=spec.height;
  sctx.clearRect(0,0,w,h);
  const bg=sctx.createLinearGradient(0,0,0,h);bg.addColorStop(0,'#0b1c28');bg.addColorStop(.52,'#06121b');bg.addColorStop(1,'#010406');sctx.fillStyle=bg;sctx.fillRect(0,0,w,h);
  sctx.lineWidth=1;
  for(let i=0;i<=12;i++){const x=i*w/12;sctx.strokeStyle=i===6?'rgba(56,217,255,.22)':'rgba(40,78,97,.28)';sctx.beginPath();sctx.moveTo(x,0);sctx.lineTo(x,h);sctx.stroke()}
  for(let i=0;i<=5;i++){const y=i*h/5;sctx.strokeStyle='rgba(40,78,97,.3)';sctx.beginPath();sctx.moveTo(0,y);sctx.lineTo(w,y);sctx.stroke()}
  const path=()=>{sctx.beginPath();a.forEach((v,i)=>{const x=i*w/(a.length-1),y=h-5-barNormalized(v)*(h-18);i?sctx.lineTo(x,y):sctx.moveTo(x,y)})};
  path();sctx.lineTo(w,h);sctx.lineTo(0,h);sctx.closePath();const fill=sctx.createLinearGradient(0,0,0,h);fill.addColorStop(0,'rgba(70,225,255,.56)');fill.addColorStop(.45,'rgba(20,129,169,.25)');fill.addColorStop(1,'rgba(4,26,38,.04)');sctx.fillStyle=fill;sctx.fill();
  path();sctx.save();sctx.shadowColor='rgba(56,217,255,.72)';sctx.shadowBlur=11;sctx.strokeStyle='rgba(56,217,255,.48)';sctx.lineWidth=5;sctx.stroke();sctx.restore();
  path();sctx.strokeStyle='#8deaff';sctx.lineWidth=2;sctx.stroke();
  sctx.fillStyle='#6d8795';sctx.font='700 17px ui-monospace,Consolas,monospace';sctx.fillText(`${(center/1e6).toFixed(6)} MHz`,16,25);
}
const palettes={
  factory:[[1,5,14],[4,24,70],[14,79,139],[20,171,190],[245,213,62],[255,105,38],[255,245,219]],
  ocean:[[0,5,15],[0,28,69],[0,74,137],[0,159,201],[97,228,237],[237,255,255]],
  viridis:[[68,1,84],[59,82,139],[33,145,140],[94,201,98],[253,231,37]],
  inferno:[[0,0,4],[66,10,104],[147,38,103],[221,81,58],[252,165,10],[252,255,164]],
  gray:[[0,0,0],[255,255,255]]
};
function gradient(t,stops){const p=t*(stops.length-1),i=Math.min(stops.length-2,Math.floor(p)),f=p-i;return stops[i].map((v,n)=>Math.round(v+(stops[i+1][n]-v)*f))}
function color(value){return gradient(normalized(value),palettes[state.palette]||palettes.factory)}
function drawWaterfallLine(a,center,y=0){const w=fall.width,img=fctx.createImageData(w,1);for(let x=0;x<w;x++){const i=Math.min(a.length-1,Math.floor(x*a.length/w)),c=color(a[i]);img.data[x*4]=c[0];img.data[x*4+1]=c[1];img.data[x*4+2]=c[2];img.data[x*4+3]=255}fctx.putImageData(img,0,y)}
function pushWaterfall(a,center,recenter){const row={bins:new Float32Array(a),center};state.waterfallRows.unshift(row);if(state.waterfallRows.length>fall.height)state.waterfallRows.length=fall.height;if(recenter){redrawWaterfall(center);return}fctx.drawImage(fall,0,0,fall.width,fall.height-1,0,1,fall.width,fall.height-1);drawWaterfallLine(a,center,0)}
function redrawWaterfall(center=state.lastCenter){const w=fall.width,h=fall.height,img=fctx.createImageData(w,h),count=Math.min(h,state.waterfallRows.length);for(let y=0;y<count;y++){const row=state.waterfallRows[y],shift=(center-row.center)*(row.bins.length-1)/48000;for(let x=0;x<w;x++){const source=x*(row.bins.length-1)/(w-1)+shift;if(source<0||source>row.bins.length-1)continue;const l=Math.floor(source),r=Math.min(row.bins.length-1,l+1),f=source-l,v=row.bins[l]+(row.bins[r]-row.bins[l])*f,c=color(v),p=(y*w+x)*4;img.data[p]=c[0];img.data[p+1]=c[1];img.data[p+2]=c[2];img.data[p+3]=255}}fctx.fillStyle='#031027';fctx.fillRect(0,0,w,h);fctx.putImageData(img,0,0)}
function updateFilterOverlay(low,high,mode=state.status?.mode){const span=48000;let left=low,right=high;if(['LSB','L-D','CWR'].includes(mode)){left=-high;right=-low}else if(mode==='CW'){left=-high/2;right=high/2}$('filterOverlay').style.left=`${50+left/span*100}%`;$('filterOverlay').style.width=`${Math.max(.2,(right-left)/span*100)}%`}

function populate(){
  modes.forEach(n=>{const b=document.createElement('button');b.textContent=n;b.dataset.value=n;b.onclick=()=>send({cmd:'mode',value:n});$('modes').appendChild(b)});
  bands.forEach(([n,f])=>{const b=document.createElement('button');b.textContent=n;b.dataset.hz=f;b.onclick=()=>send({cmd:'frequency',hz:f});$('bands').appendChild(b)});
  frontEnds.forEach(([value,label])=>{const b=document.createElement('button');b.textContent=label;b.dataset.value=value;b.onclick=()=>send({cmd:'att',value});$('attButtons').appendChild(b)});
  agcModes.forEach(([value,label])=>{const b=document.createElement('button');b.textContent=label;b.dataset.value=value;b.onclick=()=>send({cmd:'agc',value});$('agcButtons').appendChild(b)});
}
function selectDeck(name){
  const allowed=['filter','waterfall','transmit'];if(!allowed.includes(name))name='filter';state.deckTab=name;localStorage.setItem('g90DeckTab',name);
  document.querySelectorAll('.deck-tab').forEach(button=>button.classList.toggle('active',button.dataset.deckTab===name));
  document.querySelectorAll('.deck-module').forEach(panel=>panel.classList.toggle('active',panel.dataset.deckPanel===name));
}
function setDeckCollapsed(collapsed){state.deckCollapsed=!!collapsed;document.querySelector('.control-deck').classList.toggle('collapsed',state.deckCollapsed);$('deckToggle').querySelector('span').textContent=state.deckCollapsed?'POKAŻ PANEL':'UKRYJ PANEL';localStorage.setItem('g90DeckCollapsed',state.deckCollapsed?'1':'0')}
function updateVfoStepLabel(){const option=$('step').selectedOptions[0];$('vfoStepLabel').textContent=option?option.textContent:`${$('step').value} Hz`}
function openFrequency(){const hz=state.status?.freq||14225000,input=$('frequencyInput');input.value=(hz/1e6).toFixed(6);input.dataset.fresh='1';$('vfoEntryLabel').textContent=`VFO ${(state.status?.activeVfo==='B'||state.status?.activeVfoB)?'B':'A'}`;updateVfoStepLabel();$('frequencyDialog').showModal();setTimeout(()=>{input.focus();input.select()},0)}
function nudgeFrequencyEntry(direction){const input=$('frequencyInput'),parsed=parseFrequency(input.value),base=Number.isFinite(parsed)?parsed:(state.status?.freq||14225000),hz=clamp(base+direction*Number($('step').value),100000,60000000);input.value=(hz/1e6).toFixed(6);input.dataset.fresh='0';input.focus()}
function enterVfoKey(key){const input=$('frequencyInput');if(key==='clear'){input.value='';input.dataset.fresh='0'}else if(key==='back'){input.value=input.dataset.fresh==='1'?'':input.value.slice(0,-1);input.dataset.fresh='0'}else{if(input.dataset.fresh==='1'){input.value='';input.dataset.fresh='0'}if(key==='.'&&input.value.includes('.'))return;if(input.value.length<10)input.value+=key}input.focus()}
function submitFrequency(e){e.preventDefault();const hz=parseFrequency($('frequencyInput').value);if(!Number.isFinite(hz)||hz<100000||hz>60000000)return toast('Nieprawidłowa częstotliwość');if(send({cmd:'frequency',hz}))$('frequencyDialog').close()}
function startTx(kind,e){e.preventDefault();if(!state.status?.base||state.status?.demo||previewMode)return;if(state.txAction)stopTx();if(send({cmd:kind,enabled:true})){state.txAction=kind;clearInterval(state.keepalive);state.keepalive=setInterval(()=>send({cmd:'ptt_keepalive'}),200)}}
function stopTx(sendOff=true){clearInterval(state.keepalive);state.keepalive=null;if(state.txAction&&sendOff)send({cmd:state.txAction,enabled:false});state.txAction=null}
async function refreshRaw(){if(previewMode){$('headHex').textContent='Podgląd lokalny — brak ramek sprzętowych';$('bodyHex').textContent='Podgląd lokalny — brak ramek sprzętowych';return}try{const d=await fetch('/api/raw',{cache:'no-store'}).then(r=>r.json());$('headHex').textContent=groupHex(d.head)||'Brak danych';$('bodyHex').textContent=groupHex(d.body)||'Brak danych'}catch{toast('Nie udało się pobrać ramek RAW')}}
function groupHex(s){return(s||'').match(/.{1,32}/g)?.map(line=>line.match(/.{1,2}/g).join(' ')).join('\n')||''}
function updateWaterfallControls(redraw=true){const low=$('waterfallLow'),high=$('waterfallHigh');low.max=String(state.waterfallHigh-6);high.min=String(state.waterfallLow+6);if(document.activeElement!==low)low.value=state.waterfallLow;if(document.activeElement!==high)high.value=state.waterfallHigh;$('waterfallLowOut').value=`${state.waterfallLow} dB`;$('waterfallHighOut').value=`${state.waterfallHigh} dB`;$('waterfallSpan').textContent=`${state.waterfallHigh-state.waterfallLow} dB`;$('wfScaleSummary').textContent=`WF ${state.waterfallLow}–${state.waterfallHigh} dB`;rangePaint(low);rangePaint(high);if(redraw)redrawWaterfall()}
function setAdvancedDrawer(open){$('advancedDrawer').classList.toggle('open',open);$('advancedDrawer').setAttribute('aria-hidden',open?'false':'true');$('drawerScrim').hidden=!open;document.body.classList.toggle('drawer-open',open)}

function bind(){
  document.querySelectorAll('.nav-button').forEach(t=>t.onclick=()=>{document.querySelectorAll('.nav-button,.tab-panel').forEach(x=>x.classList.remove('active'));t.classList.add('active');$(`tab-${t.dataset.tab}`).classList.add('active');if(t.dataset.tab==='diagnostics')refreshRaw()});
  document.querySelectorAll('.deck-tab').forEach(button=>button.onclick=()=>selectDeck(button.dataset.deckTab));selectDeck(state.deckTab);
  $('deckToggle').onclick=()=>setDeckCollapsed(!state.deckCollapsed);setDeckCollapsed(state.deckCollapsed);
  $('advancedToggle').onclick=()=>setAdvancedDrawer(true);$('advancedClose').onclick=()=>setAdvancedDrawer(false);$('drawerScrim').onclick=()=>setAdvancedDrawer(false);document.addEventListener('keydown',e=>{if(e.key==='Escape')setAdvancedDrawer(false)});
  $('frequency').onclick=openFrequency;$('freqEntry').onclick=openFrequency;$('frequencyForm').addEventListener('submit',submitFrequency);$('frequencySubmit').onclick=submitFrequency;
  document.querySelectorAll('[data-vfo-key]').forEach(button=>button.onclick=()=>enterVfoKey(button.dataset.vfoKey));document.querySelectorAll('[data-vfo-nudge]').forEach(button=>button.onclick=()=>nudgeFrequencyEntry(Number(button.dataset.vfoNudge)));document.querySelectorAll('[data-vfo-preset]').forEach(button=>button.onclick=()=>{$('frequencyInput').value=button.dataset.vfoPreset;$('frequencyInput').dataset.fresh='0'});
  $('frequency').onwheel=e=>{e.preventDefault();send({cmd:'tune',delta:(e.deltaY<0?1:-1)*Number($('step').value)})};$('step').onchange=()=>{updateVfoStepLabel();send({cmd:'tune_step',value:Number($('step').value)})};
  $('vfoToggle').onclick=()=>send({cmd:'active_vfo',value:(state.status?.activeVfo==='B'||state.status?.activeVfoB)?'A':'B'});$('splitToggle').onclick=()=>send({cmd:'split',enabled:!state.status?.splitEnabled});$('lockToggle').onclick=()=>send({cmd:'panel_lock',enabled:!state.status?.panelLocked});
  spec.onclick=e=>{if(!state.status)return;const r=spec.getBoundingClientRect(),offset=(e.clientX-r.left)/r.width-.5;send({cmd:'frequency',hz:Math.round(state.status.freq+offset*48000)})};
  const filterSend=debounce(()=>send({cmd:'filter',low:Number($('filterLow').value),high:Number($('filterHigh').value)}),120);
  const updateFilterWidth=()=>{$('filterWidth').textContent=`${Math.max(0,(Number($('filterHigh').value)-Number($('filterLow').value))/1000).toFixed(1)} kHz`};
  $('filterLow').oninput=()=>{$('filterLowOut').value=`${$('filterLow').value} Hz`;$('passbandLow').textContent=$('filterLow').value;rangePaint($('filterLow'));updateFilterWidth();filterSend()};$('filterHigh').oninput=()=>{$('filterHighOut').value=`${$('filterHigh').value} Hz`;$('passbandHigh').textContent=$('filterHigh').value;rangePaint($('filterHigh'));updateFilterWidth();filterSend()};
  $('volumeCtl').oninput=()=>{$('volumeOut').value=$('volumeCtl').value;rangePaint($('volumeCtl'));rotaryPaint($('volumeCtl'),'volumeKnob');sendVolume()};const sendVolume=debounce(()=>send({cmd:'volume',value:Number($('volumeCtl').value)}),70);
  $('sql').oninput=()=>{$('sqlOut').value=$('sql').value;rangePaint($('sql'));rotaryPaint($('sql'),'sqlKnob');send({cmd:'sql',value:Number($('sql').value)})};
  $('rfPower').oninput=()=>{$('rfPowerOut').value=`${$('rfPower').value} W`;rangePaint($('rfPower'));send({cmd:'rf_power',value:Number($('rfPower').value)})};$('micGain').oninput=()=>{$('micGainOut').value=$('micGain').value;rangePaint($('micGain'));send({cmd:'mic_gain',value:Number($('micGain').value)})};
  $('noiseBlanker').onclick=()=>send({cmd:'noise_blanker',enabled:!state.status?.noiseBlankerEnabled});$('compressor').onclick=()=>send({cmd:'compressor',enabled:!state.status?.compressorEnabled});$('tunerPath').onclick=()=>send({cmd:'tuner',enabled:!state.status?.tunerEnabled});
  const bindRadioRange=(id,output,format,cmd)=>{const input=$(id),emit=debounce(()=>send({cmd,value:Number(input.value)}),70);input.oninput=()=>{$(output).value=format(input.value);rangePaint(input);emit()}};
  bindRadioRange('rfGain','rfGainOut',v=>`${v}%`,'rf_gain');bindRadioRange('nbLevel','nbLevelOut',v=>v,'nb_level');bindRadioRange('nbWidth','nbWidthOut',v=>v,'nb_width');bindRadioRange('rit','ritOut',v=>`${Number(v)>=0?'+':''}${v} Hz`,'rit');bindRadioRange('swrThreshold','swrThresholdOut',v=>(1.8+Number(v)*.2).toFixed(1),'swr_threshold');bindRadioRange('cwSpeed','cwSpeedOut',v=>`${v} WPM`,'cw_speed');bindRadioRange('cwQskTime','cwQskTimeOut',v=>`${Number(v)*100} ms`,'cw_qsk_time');bindRadioRange('cwRatio','cwRatioOut',v=>`1:${(2+Number(v)/10).toFixed(1)}`,'cw_ratio');bindRadioRange('auxIn','auxInOut',v=>v,'aux_in');bindRadioRange('auxOut','auxOutOut',v=>v,'aux_out');
  $('ritReset').onclick=()=>send({cmd:'rit',value:0});$('nbDrawerToggle').onclick=()=>send({cmd:'noise_blanker',enabled:!state.status?.noiseBlankerEnabled});$('cwQsk').onclick=()=>send({cmd:'cw_qsk',enabled:!state.status?.cwQskEnabled});$('cwModeB').onclick=()=>send({cmd:'cw_mode_b',enabled:!state.status?.cwModeB});$('cwDisplay').onclick=()=>send({cmd:'cw_display',enabled:!state.status?.cwDisplayEnabled});$('beep').onclick=()=>send({cmd:'beep',enabled:!state.status?.beepEnabled});$('cwKeyerMode').onchange=()=>send({cmd:'cw_keyer_mode',value:Number($('cwKeyerMode').value)});
  const changeWaterfall=()=>send({cmd:'waterfall_levels',low:state.waterfallLow,high:state.waterfallHigh});
  $('waterfallLow').oninput=()=>{state.waterfallLow=Math.min(Number($('waterfallLow').value),state.waterfallHigh-6);updateWaterfallControls(true)};$('waterfallLow').onchange=changeWaterfall;
  $('waterfallHigh').oninput=()=>{state.waterfallHigh=Math.max(Number($('waterfallHigh').value),state.waterfallLow+6);updateWaterfallControls(true)};$('waterfallHigh').onchange=changeWaterfall;
  $('palette').value=state.palette;$('palette').onchange=()=>{state.palette=$('palette').value;localStorage.setItem('g90Palette',state.palette);redrawWaterfall()};
  $('profile').onchange=()=>send({cmd:'profile',value:$('profile').value});$('demoMode').onchange=()=>send({cmd:'demo',enabled:$('demoMode').checked});
  ['uartRx','uartTx','tftPolicy','colorTheme'].forEach(id=>$(id).onchange=()=>state.hardwareDirty=true);$('brightness').oninput=()=>{state.hardwareDirty=true;$('brightnessOut').value=$('brightness').value;rangePaint($('brightness'))};
  $('saveHardware').onclick=()=>{if($('uartRx').value===$('uartTx').value)return toast('RX i TX muszą być różne');const requested={rx:Number($('uartRx').value),tx:Number($('uartTx').value),policy:Number($('tftPolicy').value),brightness:Number($('brightness').value),theme:Number($('colorTheme').value)};if(send({cmd:'uart_pins',rx:requested.rx,tx:requested.tx})&&send({cmd:'tft_settings',policy:requested.policy,brightness:requested.brightness})&&send({cmd:'tft_theme',value:requested.theme})){state.hardwareDirty=false;state.pendingHardware=requested;setTimeout(()=>{state.pendingHardware=null},2000)}};
  const ptt=$('ptt');ptt.addEventListener('pointerdown',e=>startTx('ptt',e));['pointerup','pointercancel','pointerleave'].forEach(n=>ptt.addEventListener(n,()=>{if(state.txAction==='ptt')stopTx()}));$('tune').addEventListener('click',e=>{if(state.txAction==='atu')return;startTx('atu',e)});window.addEventListener('blur',()=>stopTx());document.addEventListener('visibilitychange',()=>{if(document.hidden)stopTx()});
  $('refreshRaw').onclick=refreshRaw;$('saveNetwork').onclick=()=>send({cmd:'network',staSsid:$('staSsid').value,staPassword:$('staPassword').value,otaPassword:$('otaPassword').value});
  document.querySelectorAll('input[type=range]').forEach(rangePaint);
}

function startPreview(){
  document.body.classList.add('preview-mode');svgBadge($('wsBadge'),true,'PODGLĄD');$('footerState').textContent='lokalny podgląd · bez TX';
  const mock={type:'status',profile:'1.81',base:true,demo:false,warning:'Lokalny podgląd interfejsu — sterowanie radiem i TX są wyłączone',activeVfo:'A',freq:14195000,freqA:14195000,freqB:7117800,mode:'USB',modeA:'USB',modeB:'LSB',splitEnabled:false,panelLocked:false,volume:15,sql:0,rfPower:5,micGain:10,rfGain:72,nbLevel:5,nbWidth:4,ritHz:0,swrThresholdRaw:1,cwWpm:22,cwQskEnabled:true,cwQskTimeRaw:3,cwRatioRaw:5,cwKeyerMode:1,cwModeB:false,cwDisplayEnabled:false,cwText:'CQ CQ DE SP7THC',beepEnabled:true,auxInVolume:8,auxOutVolume:9,att:1,agc:3,tunerEnabled:false,noiseBlankerEnabled:true,compressorEnabled:false,filterLow:100,filterHigh:2700,sMeter:-83,voltage:13.8,powerW:0,po:0,swr:10,alc:24,ptt:false,tune:false,headFrames:145220,bodyOk:145186,bodyBad:2,resyncDrops:18,uartRx:4,uartTx:17,tftPolicy:2,brightness:210,colorTheme:0,tuneStep:100,staSsid:'G90-NET',waterfallLow:16,waterfallHigh:40};
  applyStatus(mock);let phase=0;state.previewTimer=setInterval(()=>{phase+=.09;const a=new Float32Array(160);for(let i=0;i<a.length;i++){const noise=17.5+Math.sin(i*1.73+phase)*.7+Math.sin(i*.27-phase*.4)*.5;const peak=(center,width,height)=>height*Math.exp(-Math.pow((i-center)/width,2));a[i]=noise+peak(42,2.1,13+Math.sin(phase)*2)+peak(119,1.4,18)+peak(131,3.8,5)}state.fftSmooth=a;state.lastCenter=mock.freq;$('fftInfo').textContent='PODGLĄD';drawSpectrum(a,mock.freq);pushWaterfall(a,mock.freq,false);mock.sMeter=-96+Math.sin(phase*.5)*7;applyStatus(mock)},140);
}
function applyPreviewCommand(command){
  if(['ptt','atu','ptt_keepalive'].includes(command.cmd)){toast('TX jest wyłączony w podglądzie');return false}
  const s=state.status;if(!s)return true;
  const map={volume:'volume',sql:'sql',rf_power:'rfPower',mic_gain:'micGain',rf_gain:'rfGain',nb_level:'nbLevel',nb_width:'nbWidth',rit:'ritHz',swr_threshold:'swrThresholdRaw',cw_speed:'cwWpm',cw_qsk_time:'cwQskTimeRaw',cw_ratio:'cwRatioRaw',cw_keyer_mode:'cwKeyerMode',aux_in:'auxInVolume',aux_out:'auxOutVolume',att:'att',agc:'agc'};if(map[command.cmd])s[map[command.cmd]]=command.value;
  if(command.cmd==='frequency'){s.freq=command.hz;s.freqA=command.hz}if(command.cmd==='tune'){s.freq+=command.delta;s.freqA=s.freq}if(command.cmd==='mode'){s.mode=command.value;s.modeA=command.value}if(command.cmd==='filter'){s.filterLow=command.low;s.filterHigh=command.high}if(command.cmd==='tuner')s.tunerEnabled=command.enabled;if(command.cmd==='noise_blanker')s.noiseBlankerEnabled=command.enabled;if(command.cmd==='compressor')s.compressorEnabled=command.enabled;if(command.cmd==='split')s.splitEnabled=command.enabled;if(command.cmd==='panel_lock')s.panelLocked=command.enabled;if(command.cmd==='waterfall_levels'){s.waterfallLow=command.low;s.waterfallHigh=command.high}if(command.cmd==='tune_step')s.tuneStep=command.value;if(command.cmd==='cw_qsk')s.cwQskEnabled=command.enabled;if(command.cmd==='cw_mode_b')s.cwModeB=command.enabled;if(command.cmd==='cw_display')s.cwDisplayEnabled=command.enabled;if(command.cmd==='beep')s.beepEnabled=command.enabled;
  applyStatus(s);return true;
}

populate();bind();updateWaterfallControls(false);fctx.fillStyle='#031027';fctx.fillRect(0,0,fall.width,fall.height);connect();
