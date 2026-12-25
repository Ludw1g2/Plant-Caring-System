const $ = (id) => document.getElementById(id);
let state = { mode: 'offline', channels: {}, history: {}, logs: [], events: [] };
let chartKey = 'soil', busy = false, lastError = '', noticeTimer;
const names = {soil:'土壤', light:'光照', water:'超声波'};
const stateNames = {NORMAL:'状态正常', BRIGHT:'亮光', DARK:'暗光', ALARM:'养护提醒', FAULT:'采集故障', UNCALIBRATED:'尚未标定', MONITOR_OFF:'原始值监测', WAITING:'确认中', NOT_CONFIGURED:'未配置'};
const readNames = {OFFLINE:'疑似离线', TIMEOUT:'采集超时', OUT_OF_RANGE:'读数越界', ECHO_HIGH:'回波持续高电平', CONFIG_ERROR:'配置错误', NOT_CONFIGURED:'未配置'};
const timeText = (t) => new Date(t*1000).toLocaleTimeString('zh-CN', {hour12:false});
const isLive = () => state.mode === 'serial' || state.mode === 'demo';
const stale = (p) => !p || !isLive() || state.server_time - p.time > 5;
function toast(text) { $('toast').textContent=text; $('toast').hidden=false; clearTimeout(noticeTimer); noticeTimer=setTimeout(()=>$('toast').hidden=true,4500); }
async function api(path, data) {
  const response = await fetch(path, data === undefined ? {cache:'no-store'} :
    {method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(data)});
  const result=await response.json();
  if(!response.ok) throw new Error(result.error || '请求失败');
  return result;
}
async function refreshPorts() {
  const list=await api('/api/ports');
  const selected=$('ports').value;
  $('ports').replaceChildren();
  for(const p of list) {
    const option=document.createElement('option');
    option.value=p.device; option.textContent=p.device+' · '+p.description;
    $('ports').append(option);
  }
  if(!list.length){const option=new Option('未发现串口，请检查 USB 连接','');$('ports').add(option);}
  if(list.some(p=>p.device===selected)) $('ports').value=selected;
  else {
    const preferred=list.find(p=>/prolific|pl2303|ch340|cp210/i.test(p.description));
    if(preferred) $('ports').value=preferred.device;
  }
}
async function action(fn) {
  if(busy) return;
  busy=true; $('connect').disabled=true; $('demo').disabled=true;
  try { await fn(); await poll(); } catch(e){toast(e.message);}
  finally {busy=false;$('connect').disabled=false;$('demo').disabled=false;}
}
$('connect').onclick=()=>action(async()=>{
  if(isLive()){await api('/api/disconnect',{});toast('已断开，串口已释放');}
  else {if(!$('ports').value) throw new Error('请先选择串口');await api('/api/connect',{port:$('ports').value});toast('连接成功，等待开发板数据');}
});
$('demo').onclick=()=>action(async()=>{await api('/api/demo',{});toast('已进入模拟演示，所有数值均为模拟数据');});
$('refresh').onclick=()=>refreshPorts().catch(e=>toast(e.message));
$('fullscreen').onclick=()=>{const work=document.fullscreenElement?document.exitFullscreen():document.documentElement.requestFullscreen();work?.catch(()=>toast('当前浏览器未能进入全屏'));};
$('terminal-toggle').onclick=()=>{const hidden=$('terminal-body').hidden;$('terminal-body').hidden=!hidden;$('terminal-toggle').setAttribute('aria-expanded',String(hidden));$('terminal-arrow').textContent=hidden?'－':'＋';};
document.querySelectorAll('[data-chart]').forEach(button=>button.onclick=()=>{
  chartKey=button.dataset.chart;
  document.querySelectorAll('[data-chart]').forEach(b=>{b.classList.toggle('active',b===button);b.setAttribute('aria-selected',String(b===button));});
  drawChart();
});
document.querySelectorAll('[data-scenario]').forEach(button=>button.onclick=()=>action(()=>api('/api/scenario',{scenario:button.dataset.scenario})));
$('export').onclick=()=>{
  const points=Object.entries(state.history||{}).flatMap(([channel,arr])=>arr.map(p=>({channel,...p}))).sort((a,b)=>a.time-b.time);
  if(!points.length) return toast('还没有可以导出的数据');
  const source=state.mode==='offline'?(state.port?'serial':'demo'):state.mode;
  const csv=['来源,时间,通道,原始值,采集状态,判断状态,AO保护',...points.map(p=>[source,new Date(p.time*1000).toISOString(),p.channel,p.value??'',p.read,p.state,p.guard??''].join(','))].join('\r\n');
  const url=URL.createObjectURL(new Blob(['\ufeff'+csv],{type:'text/csv;charset=utf-8'}));
  const a=document.createElement('a');a.href=url;a.download='青芽-'+(source==='demo'?'模拟演示':'串口记录')+'-'+Date.now()+'.csv';a.click();setTimeout(()=>URL.revokeObjectURL(url),1000);
};
function updateCard(key) {
  const p=state.channels[key], old=stale(p), valid=p && p.read==='OK' && p.value!==null;
  const card=$(key+'-card'), pill=$(key+'-state');
  let label=old ? (p?'数据已过期':'等待数据') : (readNames[p.read]||stateNames[p.state]||p.state);
  let tone='';
  if(!old && p){tone=p.read!=='OK'||p.state==='FAULT'?'bad':p.state==='ALARM'?'warn':p.state==='NORMAL'?'good':'';}
  pill.textContent=label;pill.className='state-pill '+tone;
  card.classList.toggle('alert',tone==='warn');card.classList.toggle('fault',tone==='bad');card.classList.toggle('stale',old);
  $(key+'-value').textContent=valid&&!old?String(p.value):'—';
  if(key==='soil'){
    const marker=$('soil-marker');marker.style.display=valid&&!old?'block':'none';
    marker.style.left=Math.min(100,(p?.value||0)/2047*100)+'%';
    $('led1').classList.toggle('blink',!old&&['ALARM','FAULT'].includes(p?.state));
    let text='等待采集 · 原始码不等于含水率';
    if(p&&!old) {
      if(!valid) text=(readNames[p.read]||p.read)+'，暂停养护判断';
      else if(p.value<400) text='土壤过湿 · 请停止浇水并检查盆底排水';
      else if(p.value>1900) text='读数异常 · 请检查探头和连接';
      else if(p.value>=1800) text='土壤偏干 · '+(p.state==='ALARM'?'检查是否需要浇水':'正在确认');
      else text=p.state==='ALARM'?'读数已恢复，等待连续确认解除报警':'读数处于当前正常区间 · 400–1799';
    } else if(old&&p) text='等待新数据，当前不显示为正常状态';
    $('soil-description').textContent=text;
  } else if(key==='light'){
    const level=getLightLevel(p), digital=p?.input==='DO_GPIO';
    if(!old){
      const offline=level.kind==='offline'||level.kind==='invalid';
      pill.textContent=offline?(level.kind==='offline'?'疑似离线':'采集异常'):level.label;
      pill.className='state-pill '+(offline?'bad':'good');
      card.classList.toggle('fault',offline);
      card.classList.remove('alert');
      if(p?.value!==null && Number.isFinite(p?.value))$('light-value').textContent=p.value;
    }
    $('light-fill').style.width=valid&&!old&&(level.kind==='bright'||level.kind==='dark')?
      (digital?(p.value?100:0):Math.min(100,p.value/2047*100))+'%':'0%';
    $('light-description').textContent=old?'等待新的光敏数据':level.kind==='offline'?
      '电平不在已设置亮暗区间，暂停遮光动作并检查接线':level.kind==='invalid'?
      '光敏采集异常，暂停遮光动作':digital?
      level.label+' · DO 数字电平，不能可靠区分断线与暗光':
      level.label+' · 亮 90–130，暗 1600–1800，其他值按疑似离线处理';
  } else {
    const marker=$('water-marker');marker.style.display=valid&&!old?'block':'none';marker.style.left=Math.min(100,(p?.value||0)/600*100)+'%';
    $('led2').classList.toggle('blink',!old&&['ALARM','FAULT'].includes(p?.state));
    let text='正常窗口 90–250mm · 探头到目标的距离';
    if(p&&!old){
      if(!valid) text=(readNames[p.read]||p.read)+' · 无效距离不作正常判断';
      else if(p.state==='ALARM'&&p.value>=90&&p.value<=250) text='距离已恢复 · 等待连续 3 次确认';
      else if(p.value<90) text='距离过近 · 小于 90mm，检查目标位置';
      else if(p.value>250) text='距离过远 · 大于 250mm，检查水面或目标';
    } else if(old&&p) text='等待新数据，当前距离已过期';
    $('water-description').textContent=text;
  }
}
function updateWateringAdvice() {
  const soil=state.channels.soil, water=state.channels.water;
  let title='等待土壤数据', reason='连接设备后，根据土壤状态给出建议。', tone='idle', icon='—';
  if(stale(soil)){
    if(soil){title='数据已失效';reason='等待新采样，暂不判断是否需要浇水。';}
  } else if(soil.read!=='OK'||soil.state==='FAULT'||soil.value===null||soil.value>1900){
    title='暂停浇水判断';reason='土壤采集异常，请先检查探头和接线。';tone='fault';icon='!';
  } else if(soil.value<400){
    title='过湿 · 停止浇水';reason='土壤读数低于 400，检查排水与积水情况。';tone='wet';icon='×';
  } else if(soil.state==='UNCALIBRATED'||soil.state==='NOT_CONFIGURED'){
    title='参数尚未就绪';reason='完成配置和标定后，再依据读数进行养护。';
  } else if(soil.value>=1800){
    if(soil.state!=='ALARM'){
      title='偏干 · 正在确认';reason='等待开发板完成连续采样确认。';tone='pending';icon='…';
    } else if(stale(water)||water.read!=='OK'||water.state!=='NORMAL'){
      title='偏干 · 先检查储水';reason='土壤需要关注，储水距离尚未确认正常。';tone='dry';icon='!';
    } else {
      title='偏干 · 建议浇水';reason='检查盆土，酌情少量补水后观察恢复。';tone='dry';icon='＋';
    }
  } else if(soil.state==='NORMAL'){
    title='正常 · 无需浇水';reason='当前读数在正常范围，继续观察即可。';tone='normal';icon='✓';
  } else {
    title='暂缓浇水 · 确认中';reason='读数已进入正常范围，等待连续确认。';tone='pending';icon='…';
  }
  $('watering-panel').className='watering-panel '+tone;
  $('watering-title').textContent=title;$('watering-reason').textContent=reason;
  $('watering-icon').textContent=icon;
  $('watering-raw').textContent='土壤原始码 '+(!stale(soil)&&soil.read==='OK'&&soil.value!==null?soil.value:'—');
}
function render() {
  window.dispatchEvent(new CustomEvent('garden-data',{detail:{...state,receivedAt:performance.now()}}));
  const mode=state.mode, live=isLive();
  $('mode-badge').className='badge '+(mode==='demo'?'demo':mode==='serial'?'':'offline');
  $('mode-badge').replaceChildren();
  $('mode-badge').append(document.createElement('i'),document.createTextNode(mode==='demo'?'模拟演示 · 非实测':mode==='serial'?'实时串口 · '+state.port:'尚未连接'));
  $('connect').textContent=live?'断开连接':'连接串口 ↗';
  $('ports').disabled=live;
  $('connect-description').textContent=mode==='demo'?'演示数据仅用于场景展示':mode==='serial'?'正在读取 '+state.port+' · 只读连接':'选择开发板串口，开始实时观察';
  $('demo-controls').hidden=mode!=='demo';
  document.querySelectorAll('[data-scenario]').forEach(b=>b.classList.toggle('chosen',b.dataset.scenario===state.scenario));
  const anyStale=['soil','light','water'].some(k=>stale(state.channels[k]));
  const alarms=Object.entries(state.channels).filter(([k,p])=>!stale(p)&&
    (['ALARM','FAULT'].includes(p.state)||(k==='light'&&['offline','invalid'].includes(getLightLevel(p).kind))));
  $('garden-status').textContent=!live?'等待连接':anyStale?'等待新数据':alarms.length?'需要照看':'正在观察';
  $('hero-led').classList.toggle('blink',alarms.length>0);
  $('hero-note').textContent=!live?'等待开发板数据':anyStale?'数据暂未更新':alarms.length?alarms.map(([k])=>names[k]).join('、')+'需要关注':'采集正常 · 正在观察';
  $('garden-message').textContent=mode==='demo'?'模拟花园已开启，试试下方不同养护场景。':!live?'连接设备，看看这盆植物的实时状态。':anyStale?'正在等待新数据，旧读数不会作为当前状态。':alarms.length?'有状态需要检查，先看看右侧的具体提示。':'土壤、水面距离与光照原始值正在持续更新。';
  $('garden-scene').classList.toggle('dormant',!live||anyStale);
  const water=state.channels.water, waterValid=water&&!stale(water)&&water.read==='OK'&&water.value!==null;
  $('scene-water').style.opacity=waterValid?'1':'.25';
  $('scene-distance').textContent=waterValid?water.value+' mm':water&&!stale(water)?'测距无效':'等待距离数据';
  if(waterValid){
    const surface=198+Math.min(1,water.value/500)*126;
    $('scene-water-body').setAttribute('y',surface);
    $('scene-water-body').setAttribute('height',338-surface);
    $('scene-water-surface').setAttribute('d','M450 '+surface+'q20-9 40 0t40 0 40 0 40 0v10H450Z');
  }
  $('notice').hidden=!state.error && state.uart_fault!==1;
  $('notice').textContent=state.error || (state.uart_fault===1?'开发板报告串口发送超时记录，请检查串口状态。':'');
  ['soil','light','water'].forEach(updateCard);
  updateWateringAdvice();
  // Mirrors firmware state; does not measure the physical LED voltage.
  for(const key of ['soil','water']) {
    const reading=state.channels[key], unavailable=stale(reading);
    const alarm=!unavailable&&['ALARM','FAULT'].includes(reading.state);
    const panel=$('scene-alarm-'+key);
    panel.classList.toggle('is-alarming',alarm);
    panel.classList.toggle('is-unavailable',unavailable);
    panel.classList.toggle('is-fault',!unavailable&&reading.state==='FAULT');
    let label=unavailable?'无数据':reading.state==='NORMAL'?'正常 · 熄灭':
      reading.state==='FAULT'?'采集故障':reading.state==='ALARM'?'报警 · 闪烁':'等待确认';
    if(!unavailable&&reading.state==='ALARM'&&reading.read==='OK') {
      if(key==='soil')label=reading.value<400?'过湿报警':reading.value>=1800?'偏干报警':'恢复确认中';
      else label=reading.value<90?'距离过近':reading.value>250?'距离过远':'恢复确认中';
    }
    $('scene-alarm-'+key+'-text').textContent=label;
    panel.setAttribute('aria-label',(key==='soil'?'土壤 LED1，':'距离 LED2，')+label);
  }
  $('event-count').textContent=state.events.length;
  if(state.events.length){
    const items=state.events.map(event=>{
      const row=document.createElement('div');row.className='event';
      const dot=document.createElement('span');dot.className='event-dot '+(['ALARM','FAULT'].includes(event.state)?'bad':'');
      const content=document.createElement('div'),title=document.createElement('strong'),detail=document.createElement('p'),when=document.createElement('time');
      title.textContent=names[event.channel]+' · '+(readNames[event.read]||stateNames[event.state]||event.state);
      detail.textContent=event.read+' / '+event.state;when.textContent=timeText(event.time);
      content.append(title,detail);row.append(dot,content,when);return row;
    });
    $('events').replaceChildren(...items);
  } else if(!$('events').querySelector('.empty-events')){
    const empty=document.createElement('div');empty.className='empty-events';empty.textContent='花园的故事，从连接开始';$('events').replaceChildren(empty);
  }
  const terminal=$('terminal');terminal.textContent=state.logs.length?state.logs.map(l=>'['+timeText(l.time)+'] '+l.text).join('\n'):'等待数据…';
  terminal.scrollTop=terminal.scrollHeight;
  $('data-health').textContent=(mode==='demo'?'模拟数据':mode==='serial'?'真实串口数据':'未连接')+' · '+(state.count||0)+' 条采样'+(anyStale&&live?' · 存在待更新通道':'');
  drawChart();
}
function drawChart() {
  const canvas=$('chart'), bounds=canvas.getBoundingClientRect(), ratio=window.devicePixelRatio||1;
  canvas.width=Math.round(bounds.width*ratio);canvas.height=Math.round(bounds.height*ratio);
  const ctx=canvas.getContext('2d');ctx.scale(ratio,ratio);
  const w=bounds.width,h=bounds.height,left=38,right=8,top=12,bottom=24;
  const points=state.history[chartKey]||[], values=points.filter(p=>p.read==='OK'&&p.value!==null).map(p=>p.value);
  $('chart-empty').hidden=points.length>0;
  $('chart-unit').textContent=chartKey==='water'?'探头到目标的距离 / mm':(chartKey==='soil'?'土壤':'光照')+' ADC 原始码';
  const max=chartKey==='water'?Math.max(600,...values)*1.05:2047;
  const x=i=>left+i/Math.max(29,points.length-1)*(w-left-right);
  const y=v=>top+(1-v/max)*(h-top-bottom);
  ctx.font='9px "Microsoft YaHei"';ctx.fillStyle='#a7af9a';ctx.lineWidth=1;
  for(let i=0;i<4;i++){const value=max*i/3,py=y(value);ctx.setLineDash([3,5]);ctx.strokeStyle='#eaeee1';ctx.beginPath();ctx.moveTo(left,py);ctx.lineTo(w-right,py);ctx.stroke();ctx.fillText(Math.round(value),0,py+3);}
  if(chartKey==='water'||chartKey==='soil'){
    ctx.setLineDash([]);ctx.fillStyle=chartKey==='water'?'#96bdc213':'#a7c58513';
    const min=chartKey==='water'?90:400,maxNormal=chartKey==='water'?250:1800;
    ctx.fillRect(left,y(maxNormal),w-left-right,y(min)-y(maxNormal));
  }
  const color=chartKey==='soil'?'#87a45c':chartKey==='light'?'#d7b36a':'#78a4b0';
  ctx.setLineDash([]);ctx.strokeStyle=color;ctx.lineWidth=2;ctx.lineJoin='round';
  let open=false;ctx.beginPath();
  points.forEach((p,i)=>{
    // Invalid readings and a time gap break the line.
    if(p.read!=='OK'||p.value===null){open=false;return;}
    if(i&&p.time-points[i-1].time>5) open=false;
    if(open)ctx.lineTo(x(i),y(p.value));else ctx.moveTo(x(i),y(p.value));open=true;
  });ctx.stroke();
  const last=points[points.length-1];
  if(last&&last.read==='OK'&&last.value!==null){ctx.fillStyle=color;ctx.beginPath();ctx.arc(x(points.length-1),y(last.value),3,0,Math.PI*2);ctx.fill();}
  ctx.fillStyle='#a7af9a';if(points.length){ctx.fillText(timeText(points[0].time),left,h-3);const label=timeText(points[points.length-1].time);ctx.fillText(label,Math.max(left+80,w-65),h-3);}
}
let polling=false;
async function poll(){
  if(polling)return;
  polling=true;
  try {state=await api('/api/state');lastError='';render();}
  catch(e){
    if(lastError!==e.message){lastError=e.message;toast('本地采集服务不可用，请重新启动网页服务');}
    state.mode='offline';state.error='本地采集服务未响应，页面已停止显示实时状态。';render();
  }finally{polling=false;}
}
function tick(){const now=new Date();$('date').textContent=now.toLocaleDateString('zh-CN',{year:'numeric',month:'long',day:'numeric',weekday:'long'});$('clock').textContent=now.toLocaleTimeString('zh-CN',{hour12:false});}
window.addEventListener('resize',drawChart);tick();setInterval(tick,1000);refreshPorts().catch(e=>toast(e.message));poll();setInterval(poll,600);
