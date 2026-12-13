type Reading = { time: number; mv: number; pct: number; idle: boolean };
export class History {
  samples: Reading[] = [];
  start = 0;
  low = false;
  lowSince: number | null = null;
  record(
    now: number,
    t: {
      mv: number;
      battery: number;
      speed: number;
      audio: boolean;
      fault: boolean;
    },
  ) {
    if (!this.samples.length) this.start = now;
    const prev = this.samples.at(-1);
    if (prev && now - prev.time < 2000) return;
    if (t.battery > 22) {
      this.low = false;
      this.lowSince = null;
    }
    if (t.battery <= 15 && !t.speed && !t.audio) {
      this.lowSince ??= now;
      if (now - this.lowSince >= 30000) this.low = true;
    } else this.lowSince = null;
    this.samples.push({
      time: now,
      mv: t.mv,
      pct: t.battery,
      idle: !t.audio && !t.speed && !t.fault,
    });
    if (this.samples.length > 3600) this.samples.shift();
  }
  range() {
    const last = this.samples.at(-1);
    if (!last?.idle || last.pct < 5) return "";
    const resting = this.samples.filter(
      (s, i, a) => s.idle && i >= 5 && a.slice(i - 5, i).every((x) => x.idle),
    );
    if (resting.at(-1) !== last || resting.length < 3) return "";
    const first = resting[0],
      span = last.time - first.time;
    const mid = resting.find(
      (s) =>
        s.time - first.time >= span * 0.4 && s.time - first.time <= span * 0.6,
    );
    if (
      !mid ||
      span < 600000 ||
      first.pct - last.pct < 6 ||
      resting.some((s, i) => i && s.mv > resting[i - 1].mv + 15)
    )
      return "";
    const rate = (a: Reading, b: Reading) =>
      ((a.pct - b.pct) * 60000) / (b.time - a.time);
    const a = rate(first, mid),
      b = rate(mid, last);
    if (Math.min(a, b) <= 0 || Math.max(a, b) > 1.6 * Math.min(a, b)) return "";
    return (
      Math.max(1, Math.floor((0.8 * last.pct) / Math.max(a, b))) +
      "–" +
      Math.ceil((1.2 * last.pct) / Math.min(a, b)) +
      " min"
    );
  }
}
