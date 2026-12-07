#!/usr/bin/env python3
"""Draws play sessions as one self-contained HTML page (no libraries, open it in any browser).

    python3 docs/performance/session_graph.py out.html "label=path/to/recomp_run.log" "label2=other.log" [...]
        [--align REGEX]   line that marks time zero in every log (default: the end of the tutorial, i.e. the start of
                          the Corneria load); "none" = each log's own start
        [--from S] [--to S]   keep only seconds S..T after the marker (default: marker .. end of log)

It reads the one-line-per-second record the launcher keeps ("[perf  ] second 87.4 fps, worst gap 215.5 ms") and
draws, for each session: frames per second over time, the longest frame gap in each second, and a table of how
steady the run was. Aligning on a game event lets two sessions of different length be laid on top of each other.
Needs RECOMP_FPS_EVERY_SECOND=1 (the Star Fox Recomp app sets it). No game assets are used.
"""
import html, json, re, statistics, sys

DEFAULT_ALIGN = r"Unloading /data/eclipse/ui/tuto"
COLORS_DARK = ["#338ced", "#e76624", "#00a888"]    # categorical slots 1-3 (validated on #191919)
COLORS_LIGHT = ["#257de0", "#f47230", "#00b894"]   # same hues for a light page


def parse(path, align):
    secs, t_mark = [], None
    for line in open(path, errors="replace"):
        m = re.match(r"\[\s*([\d.]+)\]", line)
        if not m:
            continue
        t = float(m.group(1))
        if t_mark is None and align and re.search(align, line):
            t_mark = t
        g = re.search(r"\] second ([\d.]+) fps, worst gap ([\d.]+) ms", line)
        if g:
            ex = {}   # fields added 2026-12-06 (older logs do not have them)
            for key, pat in (("p50", r"p50 ([\d.]+) ms"), ("p99", r"p99 ([\d.]+) ms"), ("late", r"late (\d+)"),
                             ("hitch", r"hitches (\d+)"), ("render", r"render thread ([\d.]+) ms/frame"),
                             ("core", r"on a core ([\d.]+)\)"), ("card", r"card ([\d.]+) ms/frame"),
                             ("draws", r"draws (\d+)/frame"), ("passes", r"passes ([\d.]+)/frame")):
                m2 = re.search(pat, line)
                if m2:
                    ex[key] = float(m2.group(1))
            secs.append((t, float(g.group(1)), float(g.group(2)), ex))
    if align and t_mark is None:
        print("warning: marker not found in", path, "- using the log start", file=sys.stderr)
    t0 = t_mark if t_mark is not None else (secs[0][0] if secs else 0.0)
    return [(round(t - t0, 1), f, g, ex) for t, f, g, ex in secs]


def stats(rows):
    f = [r[1] for r in rows]
    g = [r[2] for r in rows]
    if not f:
        return {}
    fs = sorted(f)
    return {
        "seconds": len(f),
        "avg": sum(f) / len(f),
        "median": statistics.median(f),
        "low5": fs[max(0, int(len(fs) * 0.05) - 1)],     # fps the worst 5 % of seconds stayed under
        "min": fs[0],
        "sd": statistics.pstdev(f),
        "u100": sum(x < 100 for x in f),
        "u80": sum(x < 80 for x in f),
        "u60": sum(x < 60 for x in f),
        "gap30": sum(x > 30 for x in g),
        "gap50": sum(x > 50 for x in g),
        **{k: statistics.mean(r[3][k] for r in rows if k in r[3]) for k in ("p99", "render", "card", "draws") if any(k in r[3] for r in rows)},
        **({"hitch": sum(r[3]["hitch"] for r in rows if "hitch" in r[3])} if any("hitch" in r[3] for r in rows) else {}),
    }


def main(argv):
    align, lo, hi, args = DEFAULT_ALIGN, None, None, []
    it = iter(argv)
    for a in it:
        if a == "--align":
            align = next(it)
        elif a == "--from":
            lo = float(next(it))
        elif a == "--to":
            hi = float(next(it))
        else:
            args.append(a)
    if align == "none":
        align = None
    if len(args) < 2:
        sys.exit(__doc__)
    out, sessions = args[0], []
    for a in args[1:]:
        label, _, path = a.partition("=")
        rows = parse(path, align)
        rows = [r for r in rows if (lo is None or r[0] >= lo) and (hi is None or r[0] <= hi) and (lo is not None or r[0] >= 0)]
        if rows:
            rows = rows[:-1]   # the last second is cut short by closing the window
        sessions.append({"label": label, "rows": rows, "stats": stats(rows)})
    if len(sessions) > 3:
        sys.exit("at most 3 sessions per page (more would need small multiples)")
    page = PAGE.replace("__DATA__", json.dumps(sessions)).replace("__DARK__", json.dumps(COLORS_DARK)) \
               .replace("__LIGHT__", json.dumps(COLORS_LIGHT)).replace("__TITLE__", html.escape(" vs ".join(s["label"] for s in sessions)))
    open(out, "w").write(page)
    for s in sessions:
        st = s["stats"]
        print("%-12s %3d s  avg %.1f  median %.1f  5%% low %.0f  min %.0f  sd %.1f  <100: %d  <60: %d  gap>30ms: %d" % (
            s["label"], st["seconds"], st["avg"], st["median"], st["low5"], st["min"], st["sd"], st["u100"], st["u60"], st["gap30"]))
    print("wrote", out)


PAGE = r"""<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><title>Star Fox Recomp: __TITLE__</title>
<meta name="viewport" content="width=device-width,initial-scale=1">
<style>
:root{color-scheme:light dark;--bg:#f6f7f8;--surface:#fff;--ink:#191919;--muted:#666;--grid:#e3e7ea;--s1:#257de0;--s2:#f47230;--s3:#00b894}
@media (prefers-color-scheme:dark){:root{--bg:#101010;--surface:#191919;--ink:#efefef;--muted:#9c9c9c;--grid:#2c2c2c;--s1:#338ced;--s2:#e76624;--s3:#00a888}}
body{margin:0;background:var(--bg);color:var(--ink);font:14px -apple-system,Helvetica,Arial,sans-serif}
main{max-width:1000px;margin:0 auto;padding:24px}
h1{font-size:20px;margin:0 0 4px}p.sub{margin:0 0 16px;color:var(--muted)}
.card{background:var(--surface);border-radius:10px;padding:16px 18px;margin:0 0 16px}
.card h2{font-size:15px;margin:0 0 2px}.card p{margin:0 0 8px;color:var(--muted);font-size:12.5px}
.legend{display:flex;gap:18px;margin:0 0 12px;flex-wrap:wrap}.legend span{display:flex;align-items:center;gap:6px}
.sw{width:16px;height:3px;border-radius:2px}
svg{width:100%;height:auto;display:block;overflow:visible}
.axis text{fill:var(--muted);font-size:11px}.grid line{stroke:var(--grid)}
#tip{position:fixed;pointer-events:none;background:var(--surface);color:var(--ink);border:1px solid var(--grid);border-radius:6px;padding:6px 9px;font-size:12px;display:none;box-shadow:0 2px 8px #0004;white-space:nowrap}
table{border-collapse:collapse;width:100%;font-variant-numeric:tabular-nums}
th,td{text-align:right;padding:6px 8px;border-bottom:1px solid var(--grid)}th:first-child,td:first-child{text-align:left}
th{color:var(--muted);font-weight:500;font-size:12px}
</style></head><body><main>
<h1>Star Fox Recomp: __TITLE__</h1>
<p class="sub">One point per second of play, laid on the same clock (time zero = the game event the logs are aligned on). Hover for exact values.</p>
<div class="card"><div class="legend" id="legend"></div>
<h2>Frames per second</h2><p>Higher and flatter is better. The dashed line is the 120 Hz screen.</p><svg id="c1" viewBox="0 0 960 300"></svg></div>
<div class="card"><h2>Longest frame in each second</h2><p>Lower is better. 8.3 ms is a frame on time at 120 Hz, 16.7 ms a missed refresh, above 33 ms you see a hitch. Clipped at 100 ms.</p><svg id="c2" viewBox="0 0 960 260"></svg></div>
<div class="card" id="card3" style="display:none"><h2>Where the time goes (new logs only)</h2><p>Per frame. Solid line: the render thread (the one that prepares every draw). Dashed line: the graphics card. The 120 Hz budget is 8.3 ms: when the solid line is above it, the processor is the limit; the card has room while the dashed line stays below the solid one.</p><svg id="c3" viewBox="0 0 960 260"></svg></div>
<div class="card"><h2>How steady was it</h2><p>Seconds are counted, not frames. "5 % low" is the fps that the worst 5 % of seconds stayed under; a smaller spread (sd) means a steadier game.</p><table id="tab"></table></div>
</main><div id="tip"></div>
<script>
const S=__DATA__,DARK=__DARK__,LIGHT=__LIGHT__;
const dark=matchMedia('(prefers-color-scheme:dark)').matches,COL=dark?DARK:LIGHT;
const NS='http://www.w3.org/2000/svg';
function el(t,a,p){const e=document.createElementNS(NS,t);for(const k in a)e.setAttribute(k,a[k]);if(p)p.appendChild(e);return e}
const tmax=Math.max(...S.map(s=>s.rows.length?s.rows[s.rows.length-1][0]:0)),tmin=Math.min(0,...S.map(s=>s.rows.length?s.rows[0][0]:0));
document.getElementById('legend').innerHTML=S.map((s,i)=>`<span><i class="sw" style="background:${COL[i]}"></i>${s.label} (${s.stats.seconds} s)</span>`).join('');
function chart(id,col,ymax,ticks,clip,fmt,multi){
 const svg=document.getElementById(id),W=960,H=+svg.viewBox.baseVal.height,L=44,R=12,T=8,B=26;
 const X=t=>L+(W-L-R)*(t-tmin)/(tmax-tmin||1),Y=v=>T+(H-T-B)*(1-Math.min(v,ymax)/ymax);
 const g=el('g',{class:'grid axis'},svg);
 ticks.forEach(v=>{el('line',{x1:L,x2:W-R,y1:Y(v),y2:Y(v)},g);const t=el('text',{x:L-6,y:Y(v)+4,'text-anchor':'end'},g);t.textContent=v});
 const step=tmax-tmin>200?30:tmax-tmin>90?20:10;
 for(let t=Math.ceil(tmin/step)*step;t<=tmax;t+=step){const x=el('text',{x:X(t),y:H-6,'text-anchor':'middle'},g);x.textContent=t+' s'}
 if(id==='c1')el('line',{x1:L,x2:W-R,y1:Y(120),y2:Y(120),stroke:'currentColor','stroke-dasharray':'4 4',opacity:.35},svg);
 S.forEach((s,i)=>{
  (multi||[[null,false]]).forEach(([key,dash])=>{
   const v=r=>key===null?r[col]:r[3][key];
   const pts=s.rows.filter(r=>v(r)!==undefined);
   if(!pts.length)return;
   const d=pts.map((r,j)=>(j?'L':'M')+X(r[0]).toFixed(1)+' '+Y(v(r)).toFixed(1)).join('');
   el('path',Object.assign({d,fill:'none',stroke:COL[i],'stroke-width':2,'stroke-linejoin':'round'},dash?{'stroke-dasharray':'6 4'}:{}),svg)})});
 const cross=el('line',{y1:T,y2:H-B,stroke:'currentColor',opacity:.3,display:'none'},svg);
 const hit=el('rect',{x:L,y:T,width:W-L-R,height:H-T-B,fill:'transparent'},svg),tip=document.getElementById('tip');
 hit.addEventListener('mousemove',e=>{
  const r=svg.getBoundingClientRect(),t=tmin+((e.clientX-r.left)/r.width*W-L)/(W-L-R)*(tmax-tmin);
  cross.setAttribute('x1',X(t));cross.setAttribute('x2',X(t));cross.setAttribute('display','');
  let h='<b>'+t.toFixed(0)+' s</b>';
  S.forEach((s,i)=>{let best=null;for(const q of s.rows)if(best===null||Math.abs(q[0]-t)<Math.abs(best[0]-t))best=q;
   if(best&&Math.abs(best[0]-t)<=3)h+='<br><i class="sw" style="display:inline-block;background:'+COL[i]+'"></i> '+s.label+': '+fmt(best)});
  tip.innerHTML=h;tip.style.display='block';tip.style.left=Math.min(e.clientX+14,innerWidth-190)+'px';tip.style.top=(e.clientY+14)+'px'});
 hit.addEventListener('mouseleave',()=>{cross.setAttribute('display','none');tip.style.display='none'});
}
chart('c1',1,130,[0,30,60,90,120],false,r=>r[1].toFixed(0)+' fps');
chart('c2',2,100,[0,8.3,16.7,33,50,100],true,r=>r[2].toFixed(0)+' ms'+(r[3].p99!==undefined?' (p99 '+r[3].p99.toFixed(0)+')':''));
if(S.some(s=>s.rows.some(r=>r[3].render!==undefined))){document.getElementById('card3').style.display='';
 chart('c3',null,30,[0,8.3,16.7,25],false,r=>(r[3].render!==undefined?'render '+r[3].render.toFixed(1)+' ms':'')+(r[3].card!==undefined?', card '+r[3].card.toFixed(1)+' ms':''),[['render',false],['card',true]])}
const rows=[['Seconds','seconds',0],['Average fps','avg',1],['Median fps','median',1],['5 % low fps','low5',0],['Lowest second','min',0],['Spread (sd)','sd',1],['Seconds under 100 fps','u100',0],['Seconds under 80 fps','u80',0],['Seconds under 60 fps','u60',0],['Seconds with a frame over 33 ms','gap30',0],['Seconds with a frame over 50 ms','gap50',0],['Average 99th-percentile frame (ms)','p99',1],['Average render thread (ms/frame)','render',1],['Average card (ms/frame)','card',1],['Average draws per frame','draws',0]];
document.getElementById('tab').innerHTML='<tr><th></th>'+S.map(s=>'<th>'+s.label+'</th>').join('')+'</tr>'+rows.map(r=>'<tr><td>'+r[0]+'</td>'+S.map(s=>'<td>'+(s.stats[r[1]]===undefined?'n/a':(+s.stats[r[1]]).toFixed(r[2]))+'</td>').join('')+'</tr>').join('');
</script></body></html>
"""

if __name__ == "__main__":
    main(sys.argv[1:])
