// Pure browser-side demonstration logic. It never writes motor commands.
import './light-level.js';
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
    const level=globalThis.getLightLevel(p);
    this.valid = Boolean(live && p && state.server_time - p.time <= 5 &&
      (level.kind==='bright'||level.kind==='dark'));
    if (!this.valid) {
      this.target = position;
      this.count = 0; this.direction = ''; this.lastTime = null;
      this.label = level.kind==='offline'?'光敏疑似离线 · 暂停动作':'光照无效 · 暂停动作';
      this.reason = '保留当前位置，等待有效数据重新确认';
      return;
    }
    if (p.time === this.lastTime) return; // Count sensor samples, not browser polls.
    this.lastTime = p.time;
    const direction = level.kind==='bright'?'open':'close';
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
