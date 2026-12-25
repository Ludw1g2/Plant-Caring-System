// Shared light classification for the card and the shade animation.
// DO_GPIO contains 0/1. DO_ADC contains ADC samples of the module's DO voltage.
globalThis.getLightLevel = function (reading) {
  if (reading?.read === 'OFFLINE') return {kind:'offline',label:'疑似离线'};
  if (!reading || reading.value === null || !Number.isFinite(reading.value)) {
    return {kind:'invalid', label:'无有效读数'};
  }
  if (reading.read !== 'OK') {
    return {kind:reading.read==='OFFLINE'?'offline':'invalid',label:'采集异常'};
  }
  if (reading.input === 'DO_GPIO') {
    if (reading.value === 0) return {kind:'bright',label:'亮光',digital:true};
    if (reading.value === 1) return {kind:'dark',label:'暗光',digital:true};
    return {kind:'offline',label:'数字电平异常',digital:true};
  }
  if (reading.value >= 90 && reading.value <= 130) return {kind:'bright',label:'亮光'};
  if (reading.value >= 1600 && reading.value <= 1800) return {kind:'dark',label:'暗光'};
  return {kind:'offline',label:'疑似离线'};
};
