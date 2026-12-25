import * as THREE from './vendor/three.module.js';
import { ShadeController } from './shade-logic.js';

const host = document.getElementById('garden-3d');
const controller = new ShadeController();
let dashboard = {mode:'offline',channels:{},server_time:0};
let extension = 0, previousTime = performance.now(), waterY = 1.18;
let renderer;
const $ = id => document.getElementById(id);
window.addEventListener('garden-data', event => {
  dashboard = event.detail;
  controller.update(dashboard, extension);
});

try {
  renderer = new THREE.WebGLRenderer({alpha:true, antialias:true, powerPreference:'low-power'});
  renderer.setPixelRatio(Math.min(devicePixelRatio, 1.7));
  renderer.outputColorSpace = THREE.SRGBColorSpace;
  renderer.toneMapping = THREE.ACESFilmicToneMapping;
  renderer.toneMappingExposure = 1.25;
  renderer.shadowMap.enabled = true;
  renderer.shadowMap.type = THREE.PCFShadowMap;
  host.append(renderer.domElement);
  host.classList.add('ready');
  document.querySelector('.garden-art').classList.add('fallback-hidden');
} catch (error) {
  host.hidden = true;
  $('shade-detail').textContent = '浏览器三维渲染不可用，保留原示意图。光照判断仍可在卡片中查看。';
  console.warn('3D garden unavailable', error.message);
}

if (renderer) {
  const scene = new THREE.Scene();
  const camera = new THREE.PerspectiveCamera(33,1,.1,40);
  camera.position.set(5.0,3.75,7.0);
  camera.zoom=1.35;
  camera.lookAt(0,1.65,0);
  scene.add(new THREE.HemisphereLight(0xfff7df,0x9eab8f,2.2));
  const sun = new THREE.DirectionalLight(0xffe4b5,3.5);
  sun.position.set(3.6,6,2.0);sun.castShadow=true;
  sun.shadow.mapSize.set(2048,2048);
  Object.assign(sun.shadow.camera,{left:-3.6,right:3.6,top:4,bottom:-3,near:.5,far:16});
  sun.shadow.normalBias=.025;sun.shadow.bias=-.0002;
  scene.add(sun);
  const fill = new THREE.DirectionalLight(0xdce8f4,.8);fill.position.set(-3,3,4);scene.add(fill);
  const reduced = matchMedia('(prefers-reduced-motion: reduce)').matches;

  // All assets are procedural meshes and textures. The motor and cloth move in 3D.
  let seed=73;
  const random=()=>{seed=(seed*1664525+1013904223)>>>0;return seed/4294967296;};
  function texture(draw,size=512) {
    const canvas=document.createElement('canvas');canvas.width=canvas.height=size;
    draw(canvas.getContext('2d'),size);
    const t=new THREE.CanvasTexture(canvas);t.colorSpace=THREE.SRGBColorSpace;
    t.anisotropy=Math.min(8,renderer.capabilities.getMaxAnisotropy());return t;
  }
  const wood=texture((ctx,s)=>{
    ctx.fillStyle='#bd8952';ctx.fillRect(0,0,s,s);
    for(let i=0;i<480;i++){const y=random()*s;ctx.strokeStyle=random()>.5?'#e7bb7a55':'#714d2f33';ctx.lineWidth=.4+random()*2;ctx.beginPath();ctx.moveTo(0,y);ctx.bezierCurveTo(s*.25,y+random()*8,s*.7,y-random()*9,s,y+random()*5);ctx.stroke();}
  });
  wood.wrapS=wood.wrapT=THREE.RepeatWrapping;
  const ceramic=texture((ctx,s)=>{
    ctx.fillStyle='#bf6f46';ctx.fillRect(0,0,s,s);
    for(let i=0;i<22000;i++){ctx.fillStyle=random()>.5?'#f5bd8630':'#743b2520';ctx.fillRect(random()*s,random()*s,1+random()*2,1+random()*2);}
  });
  const fabric=texture((ctx,s)=>{
    ctx.fillStyle='#7f8e57';ctx.fillRect(0,0,s,s);
    for(let i=0;i<s;i+=2){ctx.strokeStyle=i%4?'#dce3a82b':'#35472b20';ctx.lineWidth=.7;ctx.beginPath();ctx.moveTo(i,0);ctx.lineTo(i,s);ctx.stroke();ctx.beginPath();ctx.moveTo(0,i);ctx.lineTo(s,i);ctx.stroke();}
    for(let i=0;i<1300;i++){ctx.fillStyle='#e5e3aa18';ctx.fillRect(random()*s,random()*s,2,1);}
  });
  fabric.wrapS=fabric.wrapT=THREE.RepeatWrapping;fabric.repeat.set(4,3);
  const leafTexture=texture((ctx,s)=>{
    const grad=ctx.createLinearGradient(0,0,s,s);grad.addColorStop(0,'#608b27');grad.addColorStop(.5,'#31601c');grad.addColorStop(1,'#78a33d');ctx.fillStyle=grad;ctx.fillRect(0,0,s,s);
    for(let i=0;i<46;i++){const x=random()*s,y=random()*s;ctx.fillStyle=i%3?'#c3d27777':'#93ae3f55';ctx.beginPath();ctx.ellipse(x,y,8+random()*25,18+random()*50,random()*2,0,Math.PI*2);ctx.fill();}
    ctx.strokeStyle='#c7d787aa';ctx.lineWidth=3;ctx.beginPath();ctx.moveTo(s/2,0);ctx.lineTo(s/2,s);ctx.stroke();
    ctx.lineWidth=1;ctx.strokeStyle='#b5ce7b66';
    for(let y=35;y<s;y+=52){for(const sign of[-1,1]){ctx.beginPath();ctx.moveTo(s/2,y);ctx.bezierCurveTo(s/2+sign*60,y+15,s/2+sign*135,y+55,s/2+sign*210,y+67);ctx.stroke();}}
  });
  const metal=new THREE.MeshStandardMaterial({color:0x475844,roughness:.48,metalness:.55});
  const silver=new THREE.MeshStandardMaterial({color:0xb0b5ab,roughness:.32,metalness:.85});
  const darkMetal=new THREE.MeshStandardMaterial({color:0x26382b,roughness:.6,metalness:.55});
  const soilMat=new THREE.MeshStandardMaterial({color:0x463225,roughness:1});
  const terracotta=new THREE.MeshStandardMaterial({map:ceramic,roughness:.94});
  const woodMat=new THREE.MeshStandardMaterial({map:wood,roughness:.75});
  const leafMat=new THREE.MeshPhysicalMaterial({map:leafTexture,roughness:.52,clearcoat:.2,clearcoatRoughness:.7,side:THREE.DoubleSide});
  function mesh(geometry,material,parent=scene){const object=new THREE.Mesh(geometry,material);object.castShadow=true;object.receiveShadow=true;parent.add(object);return object;}
  function box(x,y,z,w,h,d,material,parent=scene){const o=mesh(new THREE.BoxGeometry(w,h,d),material,parent);o.position.set(x,y,z);return o;}
  function cylinder(x,y,z,rt,rb,height,material,parent=scene,segments=40){const o=mesh(new THREE.CylinderGeometry(rt,rb,height,segments),material,parent);o.position.set(x,y,z);return o;}
  const axis=new THREE.Vector3(0,1,0);
  function rod(a,b,r,material,parent=scene) {
    const o=mesh(new THREE.CylinderGeometry(r,r,1,12),material,parent);
    setRod(o,a,b);return o;
  }
  function setRod(o,a,b){const diff=new THREE.Vector3().subVectors(b,a);o.position.copy(a).add(b).multiplyScalar(.5);o.scale.y=diff.length();o.quaternion.setFromUnitVectors(axis,diff.normalize());}
  const v=(x,y,z)=>new THREE.Vector3(x,y,z);
  // Balcony corner, wood grain, slatted bench, screws and a softly lit wall.
  const floor=mesh(new THREE.PlaneGeometry(30,30),new THREE.MeshStandardMaterial({color:0xe7e3ce,roughness:1}));floor.rotation.x=-Math.PI/2;floor.receiveShadow=true;
  const wall=mesh(new THREE.PlaneGeometry(30,20),new THREE.MeshStandardMaterial({color:0xeee8d3,roughness:1}));wall.position.set(0,6,-1.55);wall.receiveShadow=true;
  for(let i=0;i<8;i++)box(0,.64,-.95+i*.3,4.2,.12,.28,woodMat);
  for(const x of[-1.8,1.8])for(const z of[-.9,.95])box(x,.3,z,.1,.6,.1,darkMetal);
  box(0,.34,-.94,3.7,.07,.07,metal);box(0,.34,.94,3.7,.07,.07,metal);
  for(const x of[-1.85,1.85])for(const z of[-.93,.95])cylinder(x,.708,z,.022,.022,.008,silver,scene,12);
  const potX=-.65,potZ=.22,table=.71;
  const points=[[.29,0],[.32,.04],[.43,.57],[.47,.61],[.47,.66],[.43,.68],[.405,.64],[.37,.15],[.28,.08],[.29,0]].map(([r,y])=>new THREE.Vector2(r,y));
  const pot=mesh(new THREE.LatheGeometry(points,80),terracotta);pot.position.set(potX,table,potZ);
  cylinder(potX,table+.025,potZ,.46,.46,.045,terracotta);
  const saucer=mesh(new THREE.TorusGeometry(.445,.035,10,64),terracotta);saucer.rotation.x=Math.PI/2;saucer.position.set(potX,table+.045,potZ);
  cylinder(potX,table+.626,potZ,.402,.402,.035,soilMat);
  for(let i=0;i<65;i++){const angle=random()*Math.PI*2,r=Math.sqrt(random())*.36;const pebble=mesh(new THREE.DodecahedronGeometry(.012+random()*.02),new THREE.MeshStandardMaterial({color:i%3?0x60432b:0xc0ad80,roughness:1}));pebble.position.set(potX+Math.cos(angle)*r,table+.65,potZ+Math.sin(angle)*r);pebble.scale.y=.5;}

  const leaves=[];
  function leafGeometry(length,width,phase) {
    const positions=[],uv=[],indices=[],rows=20,columns=12;
    for(let i=0;i<=rows;i++)for(let j=0;j<=columns;j++){
      const t=i/rows,s=j/columns*2-1;
      const half=width*Math.pow(Math.sin(Math.PI*t),.7)*(.92+.12*Math.sin(t*6+phase));
      positions.push(s*half,.12*Math.sin(t*Math.PI)-.18*t*t + .085*s*s*Math.sin(t*Math.PI),t*length);
      uv.push(j/columns,1-t);
      if(i<rows&&j<columns){const a=i*(columns+1)+j,b=a+columns+1;indices.push(a,b,a+1,b,b+1,a+1);}
    }
    const g=new THREE.BufferGeometry();g.setAttribute('position',new THREE.Float32BufferAttribute(positions,3));g.setAttribute('uv',new THREE.Float32BufferAttribute(uv,2));g.setIndex(indices);g.computeVertexNormals();return g;
  }
  for(let i=0;i<26;i++){
    const angle=i*2.39996,length=.38+random()*.28;
    const height=1.47+(i%7)*.135,spread=.15+random()*.38;
    const base=v(potX+(random()-.5)*.12,table+.65,potZ+(random()-.5)*.12);
    const tip=v(potX+Math.sin(angle)*spread,height,potZ+Math.cos(angle)*spread);
    const curve=new THREE.QuadraticBezierCurve3(base,v((base.x+tip.x)*.5,height-.1,(base.z+tip.z)*.5),tip);
    mesh(new THREE.TubeGeometry(curve,14,.012,6,false),new THREE.MeshStandardMaterial({color:i%3?0x54732a:0x7c8e39,roughness:.8}));
    const group=new THREE.Group();group.position.copy(tip);group.rotation.set(-.22+random()*.45,angle,Math.sin(angle)*.16);scene.add(group);
    const leaf=mesh(leafGeometry(length,.12+random()*.07,i),leafMat,group);
    leaves.push({group,x:group.rotation.x,z:group.rotation.z,phase:i*.8});
  }
  // Soil module above the substrate, exposed probe prongs below it.
  const pcbMat=new THREE.MeshStandardMaterial({color:0x255e4e,roughness:.65});
  const soilProbe=new THREE.Group();soilProbe.position.set(-.26,1.38,.42);soilProbe.rotation.set(.1,-.1,-.18);scene.add(soilProbe);
  box(0,0,0,.12,.17,.025,pcbMat,soilProbe);
  box(-.034,-.16,0,.015,.23,.01,silver,soilProbe);box(.034,-.16,0,.015,.23,.01,silver,soilProbe);
  for(let i=0;i<3;i++)box(-.028+i*.028,.015,.018,.015,.035,.008,darkMetal,soilProbe);

  // Roller awning. Cloth is reeled out from a fixed rear axis.
  const rearZ=-.65,rollerY=3.0,left=-1.88,right=.63;
  box(-1.98,1.81,rearZ,.09,2.21,.09,metal);
  box(-1.98,.74,rearZ,.34,.055,.31,darkMetal);
  for(const dx of[-.1,.1])for(const dz of[-.08,.08])cylinder(-1.98+dx,.772,rearZ+dz,.017,.017,.014,silver,scene,12);
  rod(v(-1.98,2.65,rearZ),v(-1.98,2.97,rearZ+.3),.027,metal);
  const roller=cylinder((left+right)/2,rollerY,rearZ,.069,.069,right-left+.16,metal);roller.rotation.z=Math.PI/2;
  const rollCover=cylinder((left+right)/2,rollerY,rearZ,.078,.078,right-left,fabricMaterial());rollCover.rotation.z=Math.PI/2;
  function fabricMaterial(){return new THREE.MeshStandardMaterial({map:fabric,color:0xd7dfb4,roughness:1,side:THREE.DoubleSide});}
  const motor=cylinder(left-.2,rollerY,rearZ,.102,.102,.28,silver);motor.rotation.z=Math.PI/2;
  box(left-.31,rollerY,rearZ,.12,.25,.25,darkMetal);
  const motorGear=new THREE.Group();motorGear.position.set(left-.27,rollerY,rearZ+.145);scene.add(motorGear);
  const gearMaterial=new THREE.MeshStandardMaterial({color:0xc8c3a7,roughness:.6,metalness:.3});
  const gear=mesh(new THREE.CylinderGeometry(.075,.075,.025,24),gearMaterial,motorGear);gear.rotation.x=Math.PI/2;
  for(let i=0;i<12;i++){const a=i/12*Math.PI*2;const tooth=box(Math.cos(a)*.078,Math.sin(a)*.078,0,.022,.025,.025,gearMaterial,motorGear);tooth.rotation.z=a;}
  const hub=mesh(new THREE.CylinderGeometry(.024,.024,.035,16),silver,motorGear);hub.rotation.x=Math.PI/2;
  const clothGeometry=new THREE.BufferGeometry(),clothRows=22,clothCols=28,clothPositions=new Float32Array((clothRows+1)*(clothCols+1)*3),clothUvs=[],clothIndices=[];
  for(let i=0;i<=clothRows;i++)for(let j=0;j<=clothCols;j++){
    clothUvs.push(j/clothCols,i/clothRows);
    if(i<clothRows&&j<clothCols){let a=i*(clothCols+1)+j,b=a+clothCols+1;clothIndices.push(a,b,a+1,b,b+1,a+1);}
  }
  clothGeometry.setAttribute('position',new THREE.BufferAttribute(clothPositions,3));clothGeometry.setAttribute('uv',new THREE.Float32BufferAttribute(clothUvs,2));clothGeometry.setIndex(clothIndices);
  const cloth=mesh(clothGeometry,fabricMaterial());
  const frontBar=rod(v(left,rollerY,rearZ),v(right,rollerY,rearZ),.026,metal);
  const arms=[];
  for(const x of[left+.045,right-.045]){
    const first=rod(v(x,2.94,rearZ),v(x,2.93,rearZ+.1),.016,metal);
    const second=rod(v(x,2.93,rearZ+.1),v(x,2.92,rearZ+.2),.016,metal);
    const hinge=mesh(new THREE.SphereGeometry(.035,12,8),silver);
    arms.push({x,first,second,hinge});
  }
  const seamLeft=rod(v(left,rollerY,rearZ),v(left,rollerY,rearZ+.1),.008,metal);
  const seamRight=rod(v(right,rollerY,rearZ),v(right,rollerY,rearZ+.1),.008,metal);

  // External light sensor remains outside the awning's horizontal coverage.
  box(.94,1.39,-.55,.032,1.36,.032,metal);
  box(.94,.74,-.55,.24,.035,.2,metal);
  const lightSensor=new THREE.Group();lightSensor.position.set(.94,2.09,-.55);lightSensor.rotation.set(-.25,0,0);scene.add(lightSensor);
  box(0,0,0,.22,.26,.025,pcbMat,lightSensor);
  const lightDisc=mesh(new THREE.CylinderGeometry(.065,.065,.018,30),new THREE.MeshStandardMaterial({color:0xd6b683,roughness:.7}),lightSensor);lightDisc.rotation.x=Math.PI/2;lightDisc.position.z=.022;
  for(let i=0;i<5;i++)box(0,(i-2)*.019,.035,.078,.006,.004,metal,lightSensor);
  for(const x of[-.085,.085])for(const y of[-.105,.105]){const screw=mesh(new THREE.SphereGeometry(.009,8,6),silver,lightSensor);screw.position.set(x,y,.02);}
  // Reservoir and downward-facing ultrasonic transducers.
  const tx=1.38,tz=.35;
  const glass=new THREE.MeshPhysicalMaterial({color:0xecf8f3,roughness:.12,metalness:0,transparent:true,opacity:.21,side:THREE.DoubleSide,depthWrite:false});
  const tank=cylinder(tx,1.25,tz,.36,.36,1.02,glass,scene,64);tank.castShadow=false;
  cylinder(tx,.75,tz,.385,.385,.085,metal);cylinder(tx,1.8,tz,.385,.385,.08,metal);
  const waterMaterial=new THREE.MeshPhysicalMaterial({color:0x80becb,transparent:true,opacity:.61,roughness:.18,metalness:.05,depthWrite:false});
  const waterVolume=cylinder(tx,.95,tz,.345,.345,.4,waterMaterial,scene,64);waterVolume.castShadow=false;
  const waterSurface=mesh(new THREE.CircleGeometry(.345,64),new THREE.MeshStandardMaterial({color:0x97d1d4,transparent:true,opacity:.7,roughness:.18}));waterSurface.rotation.x=-Math.PI/2;waterSurface.position.set(tx,1.16,tz);waterSurface.castShadow=false;
  for(const dx of[-.105,.105])cylinder(tx+dx,1.71,tz,.068,.068,.12,silver,scene,24);
  const rings=[];
  for(let i=0;i<3;i++){const ring=mesh(new THREE.TorusGeometry(.07,.003,4,36),new THREE.MeshBasicMaterial({color:0xc8efec,transparent:true,opacity:.5}));ring.rotation.x=Math.PI/2;ring.position.set(tx,1.16,tz);ring.castShadow=false;rings.push(ring);}
  for(let i=0;i<6;i++)box(tx-.31,.85+i*.13,tz+.2,.045,.008,.008,metal);
  const board=box(.47,.76,.92,.38,.04,.26,pcbMat);
  box(.47,.795,.92,.13,.02,.11,darkMetal);
  for(let i=0;i<7;i++)box(.32+i*.045,.8,1.015,.014,.02,.025,silver);
  function wire(points,color) {const c=new THREE.CatmullRomCurve3(points);const o=mesh(new THREE.TubeGeometry(c,36,.008,5,false),new THREE.MeshStandardMaterial({color,roughness:.7}));o.castShadow=false;}
  wire([v(-.26,1.45,.42),v(-.1,1.47,.5),v(.05,.77,.73),v(.4,.8,.9)],0x56745c);
  wire([v(.94,2.04,-.55),v(.97,1.8,-.56),v(.97,.8,-.4),v(.56,.8,.9)],0xc2a45e);
  wire([v(tx,1.78,tz),v(tx+.4,1.8,tz),v(tx+.43,.81,tz),v(.6,.8,.94)],0x739e9a);

  const lightLabel=document.createElement('span');lightLabel.className='scene-label light-sensor-label';lightLabel.textContent='外置光敏';host.append(lightLabel);
  const shadeLabel=document.createElement('span');shadeLabel.className='scene-label shade-motor-label';shadeLabel.textContent='电机卷轴';host.append(shadeLabel);
  function projectLabel(element,position){const p=position.clone().project(camera);element.style.left=(p.x*.5+.5)*100+'%';element.style.top=(-p.y*.5+.5)*100+'%';}
  const resize=()=>{const w=host.clientWidth,h=host.clientHeight;if(!w||!h)return;renderer.setSize(w,h,false);camera.aspect=w/h;camera.zoom=camera.aspect<1.4?1.1:1.35;camera.updateProjectionMatrix();projectLabel(lightLabel,v(.94,2.35,-.55));projectLabel(shadeLabel,v(-2.03,3.25,rearZ));};
  new ResizeObserver(resize).observe(host);resize();
  let frame=0;
  function animate(now) {
    requestAnimationFrame(animate);
    const dt=Math.min(.1,(now-previousTime)/1000);previousTime=now;
    if(document.hidden)return;
    // A reading that goes stale between HTTP updates must also stop the mechanism.
    const p=dashboard.channels?.light;
    const effectiveNow=(dashboard.server_time||0)+(performance.now()-(dashboard.receivedAt||performance.now()))/1000;
    const fresh=controller.valid&&p&&effectiveNow-p.time<=5;
    const before=extension;
    if(fresh){const delta=controller.target-extension;extension+=Math.sign(delta)*Math.min(Math.abs(delta),dt/3.6);}
    const moving=Math.abs(extension-before)>.00001;
    const smooth=extension*extension*(3-2*extension),length=.035+smooth*1.62;
    const frontY=rollerY-.27*smooth,frontZ=rearZ+length;
    for(let i=0;i<=clothRows;i++)for(let j=0;j<=clothCols;j++){
      const u=j/clothCols,t=i/clothRows,index=(i*(clothCols+1)+j)*3;
      clothPositions[index]=left+(right-left)*u;
      clothPositions[index+1]=rollerY+(frontY-rollerY)*t-.045*Math.sin(Math.PI*t)*smooth+
        (reduced?0:.0025*Math.sin(now*.0014+t*6+u*3)*Math.sin(Math.PI*t)*smooth);
      clothPositions[index+2]=rearZ+length*t;
    }
    clothGeometry.attributes.position.needsUpdate=true;clothGeometry.computeVertexNormals();
    cloth.visible=extension>.015;
    setRod(frontBar,v(left,frontY,frontZ),v(right,frontY,frontZ));
    setRod(seamLeft,v(left,rollerY,rearZ),v(left,frontY,frontZ));
    setRod(seamRight,v(right,rollerY,rearZ),v(right,frontY,frontZ));
    for(const arm of arms){
      const a=v(arm.x,2.94,rearZ),b=v(arm.x,frontY-.025,frontZ);
      // Two rigid links of equal length fold outward as the front bar travels.
      const middle=a.clone().add(b).multiplyScalar(.5);
      const separation=a.distanceTo(b),link=.87;
      middle.x+=(arm.x<(left+right)/2?1:-1)*Math.sqrt(Math.max(0,link*link-separation*separation/4));
      setRod(arm.first,a,middle);setRod(arm.second,middle,b);arm.hinge.position.copy(middle);
    }
    rollCover.rotation.x=extension*9;motorGear.rotation.z=-extension*11;
    if(!reduced)leaves.forEach(leaf=>{leaf.group.rotation.x=leaf.x+Math.sin(now*.00065+leaf.phase)*.012;leaf.group.rotation.z=leaf.z+Math.sin(now*.0008+leaf.phase)*.009;});
    const water=dashboard.channels?.water;
    const waterValid=['serial','demo'].includes(dashboard.mode)&&water&&dashboard.server_time-water.time<5&&water.read==='OK'&&water.value!==null;
    const targetY=waterValid?1.7-THREE.MathUtils.clamp(water.value/1000,.04,.9):1.05;
    waterY+=(targetY-waterY)*Math.min(1,dt*3);
    waterSurface.position.y=waterY;waterVolume.position.y=(waterY+.79)/2;waterVolume.scale.y=Math.max(.01,(waterY-.79)/.4);
    waterMaterial.opacity=waterValid?.61:.12;
    rings.forEach((r,i)=>{const t=((now*.00025+i/3)%1);r.position.y=waterY+.003;r.scale.setScalar(.4+t*2);r.material.opacity=waterValid?(1-t)*.4:0;});
    // Lighting follows the supplied bright/dark interpretation, not uncalibrated lux.
    const brightness=fresh?THREE.MathUtils.clamp((1500-p.value)/1300,0,1):.35;
    sun.intensity+=(1.2+brightness*2.5-sun.intensity)*Math.min(1,dt*1.5);
    if(++frame%5===0){
      $('shade-status').textContent=fresh?(moving?(controller.target?'正在展开…':'正在收回…'):controller.label):
        controller.valid?'数据过期 · 暂停动作':controller.label;
      $('shade-position').textContent='展开 '+Math.round(extension*100)+'%';
      $('shade-progress').style.width=extension*100+'%';
      $('shade-indicator').classList.toggle('moving',moving);
      $('shade-detail').textContent=(fresh?controller.reason:'保留当前位置，等待有效数据重新确认')+'。仅为网页动作示意。';
    }
    renderer.render(scene,camera);
  }
  requestAnimationFrame(animate);
}
