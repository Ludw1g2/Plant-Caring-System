// Pure browser-side demonstration logic. It never writes motor commands.
export class ShadeController {
  constructor() { this.reset(); }
  reset() {
    this.target = 0; this.direction = ''; this.count = 0;
    this.lastTime = null; this.source = null; this.valid = false;
    this.label = '等待有效光照数据'; this.reason = '';
  }
  update(state, position = this.target) {
    const source = state.mode + ':' + (state.port || '');
    if (source !== this.source) { this.reset(); this.source = source; this.target = position; }
    const p = state.channels?.light;
    const live = state.mode === 'serial' || state.mode === 'demo';
    this.valid = Boolean(live && p && state.server_time - p.time <= 5 &&
      p.read === 'OK' && Number.isFinite(p.value) && p.value >= 0 && p.value <= 2047);
    if (!this.valid) {
      this.target = position;
      this.count = 0; this.direction = ''; this.lastTime = null;
      this.label = '光照无效 · 暂停动作'; this.reason = '保留当前位置，等待有效数据重新确认';
      return;
    }
    if (p.time === this.lastTime) return; // Count sensor samples, not browser polls.
    this.lastTime = p.time;
    const direction = p.value < 200 ? 'open' : p.value > 1500 ? 'close' : 'hold';
    if (direction === 'hold') {
      this.count = 0; this.direction = ''; this.label = '光照居中 · 保持位置';
      this.reason = '200～1500 之间不发起新的动作'; return;
    }
    if (direction !== this.direction) { this.count = 0; this.direction = direction; }
    this.count = Math.min(3, this.count + 1);
    if (this.count < 3) {
      this.label = (direction === 'open' ? '亮光' : '暗光') + '确认 ' + this.count + '/3';
      this.reason = '连续 3 次有效采样后动作'; return;
    }
    this.target = direction === 'open' ? 1 : 0;
    this.label = direction === 'open' ? '亮光 · 展开遮阳布' : '暗光 · 收回遮阳布';
    this.reason = '仅驱动网页三维机构，未发送硬件控制命令';
  }
}
