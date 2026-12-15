#ifndef WEB_PAGE_H
#define WEB_PAGE_H

/* ---------------------------------------------------------------------------
 *  内置网页（也是出厂默认界面）
 *
 *  这个文件是【生成】的，不要手改。
 *  唯一真源：ESP32/web/index.html
 *  改完真源后跑 ESP32\tools\gen_web_page.ps1 重新生成。
 *
 *  以前 index.html 和这里各存一份、逐字手工复制，改一处忘另一处，
 *  出过好几次"手机打开还是旧界面"的问题，所以改成生成。
 * ------------------------------------------------------------------------- */

static const char PAGE_HTML[] = R"rawliteral(
<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#FFFCF2">
<title>奶蛙 MIDI 键盘 · 控制台</title>
<style>
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
:root{
  /* 奶蛙配色（参考 milkyfrog.com）：奶白底 + 奶油黄 + 眼圈绿 + 墨黑描边 */
  --milk:#FFFCF2;          /* 奶白页面底 */
  --milk-warm:#F8F3E4;     /* 暖奶黄底 */
  --card:#FFFDF7;          /* 卡片白 */
  --frog:#FFD83D;          /* 奶蛙黄 主色 */
  --frog-deep:#F5C518;     /* 深一档黄 */
  --frog-soft:#FFF1B8;     /* 浅黄底 */
  --eye-g:#83CC73;         /* 眼圈绿 */
  --ink:#1A1612;           /* 主文字 / 描边（不用纯黑） */
  --ink-soft:#4D453B;
  --ink-mute:#948876;
  --tongue:#FF4D4D;        /* 舌头红 强调 / 报错 */
  --line:#E8DFC9;          /* 细分隔线 */
  --r:20px;
  --f-sans:"Noto Sans SC","PingFang SC","HarmonyOS Sans SC","Microsoft YaHei",system-ui,-apple-system,"Segoe UI",sans-serif;
  --f-mono:"JetBrains Mono",ui-monospace,SFMono-Regular,Consolas,monospace;
}
html,body{margin:0;padding:0}
body{
  background:var(--milk); color:var(--ink);
  font:15px/1.55 var(--f-sans);
  padding-bottom:34px; overflow-x:hidden;
  -webkit-font-smoothing:antialiased;
}
body::before{
  content:""; position:fixed; inset:0; pointer-events:none; z-index:0;
  background:
    radial-gradient(760px 460px at 8% -10%, rgba(255,216,61,.34), transparent 62%),
    radial-gradient(620px 420px at 96% 2%, rgba(131,204,115,.18), transparent 60%),
    radial-gradient(rgba(26,22,18,.05) 1.2px, transparent 1.3px);
  background-size:auto,auto,22px 22px;
}
.wrap{position:relative;z-index:1;max-width:880px;margin:0 auto;padding:0 14px}
::selection{background:var(--frog);color:var(--ink)}

/* ---------- 顶栏 ---------- */
.top{
  position:sticky;top:0;z-index:50;backdrop-filter:blur(14px);-webkit-backdrop-filter:blur(14px);
  background:rgba(255,252,242,.88);
  border-bottom:2px solid var(--ink);
}
.topin{max-width:880px;margin:0 auto;padding:0 14px;height:58px;display:flex;align-items:center;gap:12px}
.brand{display:flex;align-items:center;gap:9px;font-weight:900;letter-spacing:.3px;font-size:16px;flex:1;min-width:0}
.logo{width:36px;height:36px;flex:none;display:block}
.logo svg{display:block;width:100%;height:100%}
.brand small{display:block;font-weight:600;font-size:11px;color:var(--ink-mute);letter-spacing:0}
.lamps{display:flex;gap:6px;flex:none}
.lamp{
  display:flex;align-items:center;gap:5px;font-size:11px;font-weight:700;color:var(--ink-mute);
  padding:4px 9px;border-radius:999px;background:var(--card);border:1.5px solid var(--ink);
}
.lamp i{width:9px;height:9px;border-radius:50%;background:#D9CFBA;border:1.5px solid var(--ink);transition:.25s}
.lamp.on i{background:var(--eye-g);box-shadow:0 0 0 2px rgba(131,204,115,.35)}
.lamp.err i{background:var(--tongue);box-shadow:0 0 0 2px rgba(255,77,77,.28)}
.lamp.on{color:var(--ink);background:var(--frog-soft)}
@media (max-width:400px){.lamp{padding:4px 7px;gap:4px;font-size:10.5px}.lamps{gap:4px}.brand{font-size:15px}}

/* ---------- Tab ---------- */
.tabs{
  position:sticky;top:60px;z-index:40;display:grid;grid-template-columns:repeat(5,1fr);gap:6px;
  max-width:880px;margin:0 auto;padding:10px 14px;
  background:rgba(255,252,242,.92);
  backdrop-filter:blur(12px);-webkit-backdrop-filter:blur(12px);
  border-bottom:2px solid var(--ink);
}
.tabs button{
  appearance:none;border:2px solid var(--ink);background:var(--card);color:var(--ink-soft);
  padding:7px 4px;border-radius:999px;font-size:13.5px;font-weight:800;cursor:pointer;
  font-family:inherit;box-shadow:0 3px 0 var(--ink);
  transition:transform .1s,box-shadow .1s,background .15s;
}
.tabs button:active{transform:translateY(3px);box-shadow:0 0 0 var(--ink)}
.tabs button.on{color:var(--ink);background:var(--frog)}
.pane{display:none}
.pane.on{display:block;animation:fade .28s ease}
@keyframes fade{from{opacity:0;transform:translateY(6px)}to{opacity:1;transform:none}}

/* ---------- 奶蛙欢迎条 ---------- */
.froghero{
  display:flex;align-items:center;gap:12px;margin:12px 0 0;
  background:var(--card);border:2px solid var(--ink);border-radius:var(--r);
  box-shadow:0 4px 0 var(--ink);padding:8px 14px 8px 8px;position:relative;overflow:hidden;
}
.froghero::after{content:"";position:absolute;right:-26px;top:-30px;width:110px;height:110px;border-radius:50%;
  background:radial-gradient(circle,rgba(255,216,61,.5),rgba(255,216,61,0) 70%);pointer-events:none}
.froghero .frogbig{width:58px;height:78px;flex:none;display:block;position:relative;z-index:1;
  animation:frogBob 3.2s ease-in-out infinite}
@keyframes frogBob{0%,100%{transform:translateY(0) rotate(-1.5deg)}50%{transform:translateY(-3px) rotate(1.5deg)}}
@media (prefers-reduced-motion:reduce){.froghero .frogbig{animation:none}}
.froghero-t{position:relative;z-index:1;min-width:0}
.froghero-t b{display:block;font-size:17px;font-weight:900;line-height:1.25;letter-spacing:.3px}
.froghero-t span{display:block;font-size:12.5px;color:var(--ink-soft);margin-top:2px}

/* ---------- 卡片 ---------- */
.card{
  background:var(--card);border:2px solid var(--ink);border-radius:var(--r);
  padding:15px 15px 16px;margin:12px 0;
  box-shadow:0 4px 0 var(--ink);
}
.card h2{
  font-size:16px;margin:0 0 13px;display:flex;align-items:center;gap:8px;
  font-weight:900;letter-spacing:.2px;color:var(--ink);
}
/* 标题前的小圆点 = 奶蛙的眼：绿圈黑瞳 */
.card h2::before{
  content:"";width:13px;height:13px;border-radius:50%;flex:none;
  background:radial-gradient(circle at 50% 52%, var(--ink) 0 34%, var(--eye-g) 35% 100%);
}
.card h2 em{font-style:normal;margin-left:auto;font-size:11px;color:var(--ink-mute);font-weight:600}
.hint{font-size:12.5px;color:var(--ink-mute);line-height:1.65;margin:9px 0 0}
.warnbox{
  margin-top:11px;padding:9px 11px;border-radius:14px;font-size:12.5px;line-height:1.6;
  color:var(--ink-soft);background:var(--frog-soft);border:1.5px solid var(--ink);
}
.okbox{color:var(--ink-soft);background:#E9F6E4;border-color:var(--ink)}

/* ---------- 屏幕镜像（墨黑屏 + 奶蛙黄字） ---------- */
.screen{
  border-radius:16px;padding:14px 16px;position:relative;overflow:hidden;
  background:var(--ink);
  border:2px solid var(--ink);
  box-shadow:0 3px 0 rgba(26,22,18,.35);
}
.screen .glow{position:absolute;inset:0;pointer-events:none;
  background:radial-gradient(320px 120px at 18% 0,rgba(255,216,61,.18),transparent 70%)}
.scrrow{position:relative;display:flex;align-items:baseline;gap:10px}
#scrName{font-size:19px;font-weight:800;letter-spacing:1px;color:var(--frog)}
#scrPage{margin-left:auto;font-size:11px;color:var(--ink-mute);font-variant-numeric:tabular-nums}
#scrHint{position:relative;font-size:12.5px;color:#CFC4AE;margin-top:7px;line-height:1.55}
.scrline{height:1px;background:linear-gradient(to right,var(--frog),transparent);opacity:.6;margin:11px 0 9px}
.bar{height:7px;border-radius:99px;background:rgba(255,255,255,.12);overflow:hidden;position:relative}
.bar > i{display:block;height:100%;width:0;border-radius:99px;
  background:linear-gradient(90deg,var(--frog),#FFF1B8);transition:width .35s ease}
.small{font-size:11px;color:var(--ink-mute);font-variant-numeric:tabular-nums}

/* ---------- 琴键（奶白键帽 + 墨线描边，按下变奶蛙黄） ---------- */
.keys{display:grid;grid-template-columns:repeat(5,1fr);gap:8px;margin-top:4px}
.key{
  position:relative;user-select:none;cursor:pointer;border-radius:14px;padding:14px 2px 11px;
  background:var(--card);
  border:2px solid var(--ink);
  box-shadow:0 4px 0 var(--ink);
  text-align:center;transition:transform .07s,box-shadow .07s,background .1s;
}
.key b{display:block;font-size:15px;font-weight:800;color:var(--ink);font-variant-numeric:tabular-nums}
.key s{display:block;text-decoration:none;font-size:10px;color:var(--ink-mute);margin-top:3px}
.key.press{
  transform:translateY(4px);box-shadow:0 0 0 var(--ink);
  background:var(--frog);
}
.key.auto{background:var(--frog-soft);box-shadow:0 4px 0 var(--ink),0 0 0 3px var(--eye-g)}
.key.hit{animation:hitpop .26s ease}
@keyframes hitpop{0%{transform:scale(.94)}60%{transform:scale(1.04)}100%{transform:none}}

/* ---------- 参数 ---------- */
.row{display:grid;grid-template-columns:72px 1fr 96px;gap:11px;align-items:center;margin:11px 0}
.row label{font-size:12.5px;color:var(--ink-soft);font-weight:600}
.row .val{font-size:12px;color:var(--ink);text-align:right;font-variant-numeric:tabular-nums;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;font-weight:600}
input[type=range]{-webkit-appearance:none;appearance:none;width:100%;height:26px;background:transparent;margin:0}
input[type=range]::-webkit-slider-runnable-track{height:8px;border-radius:99px;background:var(--frog);border:1.5px solid var(--ink)}
input[type=range]::-webkit-slider-thumb{
  -webkit-appearance:none;width:22px;height:22px;border-radius:50%;margin-top:-5.5px;
  background:var(--card);border:2px solid var(--ink);box-shadow:0 2px 0 var(--ink);
}
input[type=range]::-moz-range-track{height:8px;border-radius:99px;background:var(--frog);border:1.5px solid var(--ink)}
input[type=range]::-moz-range-thumb{width:18px;height:18px;border-radius:50%;background:var(--card);border:2px solid var(--ink)}
.sw{
  appearance:none;border:2px solid var(--ink);background:var(--card);color:var(--ink-soft);
  border-radius:999px;padding:5px 14px;font-size:12.5px;cursor:pointer;font-family:inherit;font-weight:800;
  box-shadow:0 3px 0 var(--ink);transition:transform .1s,box-shadow .1s,background .15s;
}
.sw:active{transform:translateY(3px);box-shadow:0 0 0 var(--ink)}
.sw.on{color:var(--ink);background:var(--frog)}
.grp{font-size:11px;color:var(--ink-mute);letter-spacing:1.5px;margin:16px 0 6px;text-transform:uppercase;font-weight:700}

/* ---------- 播放器 ---------- */
.player{padding:14px}
.pltop{display:flex;align-items:center;gap:10px}
#mp3Name{font-size:15px;font-weight:800;flex:1;min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.pill{font-size:11px;font-weight:700;padding:3px 10px;border-radius:99px;border:1.5px solid var(--ink);color:var(--ink-mute);background:var(--milk);flex:none}
.pill.on{color:var(--ink);border-color:var(--ink);background:var(--frog)}
.seekwrap{margin-top:12px}
.seekrow{display:flex;justify-content:space-between;font-size:11.5px;color:var(--ink-mute);font-variant-numeric:tabular-nums;margin-top:5px}
#mp3Seek{height:30px}
#mp3Seek::-webkit-slider-runnable-track{height:8px}
#mp3Seek::-webkit-slider-thumb{width:24px;height:24px;margin-top:-6.5px}
#mp3Seek:disabled{opacity:.4}
.btnrow{display:flex;gap:8px;margin-top:12px;flex-wrap:wrap}
.btn{
  appearance:none;font-family:inherit;font-size:13px;font-weight:800;cursor:pointer;
  padding:9px 18px;border-radius:999px;border:2px solid var(--ink);
  background:var(--card);color:var(--ink);
  box-shadow:0 3px 0 var(--ink);
  transition:transform .1s,box-shadow .1s,background .15s;
}
.btn:hover{background:var(--frog-soft)}
.btn:active{transform:translateY(3px);box-shadow:0 0 0 var(--ink)}
.btn:disabled{opacity:.38;cursor:not-allowed}
.btn.primary{background:var(--frog);color:var(--ink)}
.btn.primary:hover{background:#FFE066}
.btn.ghost{background:transparent;box-shadow:0 3px 0 transparent}
.btn.ghost:hover{background:var(--frog-soft);box-shadow:0 3px 0 var(--ink)}
.btn.danger{color:var(--tongue);border-color:var(--tongue)}
.btn.sm{padding:5px 12px;font-size:12px;box-shadow:0 2px 0 var(--ink)}
.upbar{display:flex;align-items:center;gap:10px;flex-wrap:wrap;margin:8px 0 0}
.uptrack{flex:1 1 140px;min-width:90px;height:14px;border-radius:999px;background:var(--milk-warm);border:1.5px solid var(--ink);overflow:hidden}
.upfill{height:100%;width:0;border-radius:999px;background:var(--frog);transition:width .15s}
.uptxt{font-size:12px;color:var(--ink-soft);white-space:nowrap;flex:0 1 auto;min-width:0}
@keyframes indet{0%{transform:translateX(-100%)}100%{transform:translateX(300%)}}
.upfill.indet{width:40%!important;animation:indet 1.1s infinite linear}

/* ---------- 列表 ---------- */
.list{display:flex;flex-direction:column;gap:7px;margin-top:4px}
.item{
  display:flex;align-items:center;gap:10px;padding:10px 12px;border-radius:14px;
  background:var(--milk);border:1.5px solid var(--ink);transition:.16s;
}
.item:hover{background:var(--frog-soft)}
.item.on{border-color:var(--ink);background:var(--frog-soft)}
.item .nm{flex:1;min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;font-size:13.5px;cursor:pointer;font-weight:600}
.item .sz{font-size:11px;color:var(--ink-mute);flex:none;font-variant-numeric:tabular-nums}
.item button{
  appearance:none;border:1.5px solid var(--ink);background:var(--card);color:var(--ink-soft);
  width:28px;height:28px;border-radius:50%;font-size:14px;cursor:pointer;flex:none;line-height:1;font-family:inherit;
}
.item button:hover{background:var(--frog);color:var(--ink)}
.empty{font-size:12.5px;color:var(--ink-mute);padding:16px 0;text-align:center}

/* ---------- 游戏 ---------- */
.gamebar{display:flex;align-items:center;gap:10px;margin-bottom:11px;flex-wrap:wrap}
.score{display:flex;gap:14px;font-variant-numeric:tabular-nums}
.listen-card{padding:11px 15px}
.listen{display:flex;align-items:center;gap:10px;font-size:13px;color:var(--ink-soft)}
.lk-tag{flex:none;font-size:11px;letter-spacing:1px;color:var(--ink);background:var(--frog);
  border:1.5px solid var(--ink);padding:2px 9px;border-radius:999px;font-weight:800}
#lastKey{font-variant-numeric:tabular-nums;transition:color .15s}
.score span{font-size:11px;color:var(--ink-mute)}
.score b{font-size:19px;color:var(--ink)}
#tilesWrap{position:relative;border-radius:16px;overflow:hidden;background:var(--milk);border:2px solid var(--ink)}
#tilesCv{display:block;width:100%;touch-action:none}
.tilesover{
  position:absolute;inset:0;display:grid;place-items:center;text-align:center;padding:20px;
  background:rgba(255,252,242,.9);backdrop-filter:blur(2px);font-size:13px;color:var(--ink-soft);line-height:1.8;
}
.tilesover b{display:block;font-size:17px;color:var(--ink);margin-bottom:6px}
.pitch{
  display:grid;place-items:center;text-align:center;padding:22px 10px;
  border-radius:16px;background:var(--frog-soft);
  border:2px solid var(--ink);
  box-shadow:0 3px 0 var(--ink);
}
#pTarget{font-size:46px;font-weight:900;letter-spacing:2px;color:var(--ink);line-height:1.1}
#pSub{font-size:12.5px;color:var(--ink-soft);margin-top:6px}
.tline{height:10px;border-radius:999px;background:var(--card);border:1.5px solid var(--ink);overflow:hidden;margin-top:16px;width:100%}
.tline > i{display:block;height:100%;width:100%;background:var(--frog);transition:width .1s linear}
.goalbar{display:flex;justify-content:space-between;font-size:11px;color:var(--ink-soft);margin-top:9px;font-variant-numeric:tabular-nums}

/* 音高对照：15 格一排，目标音高亮 */
.pitchref{margin:13px 0 0}
.prhead{display:flex;align-items:center;justify-content:space-between;font-size:12px;color:var(--ink-soft);margin-bottom:7px;font-weight:600}
.prhead em{font-style:normal;font-size:11px;color:var(--ink-mute);font-weight:500}
.prgrid{display:grid;grid-template-columns:repeat(5,1fr);gap:6px}
.prcell{
  border-radius:12px;border:1.5px solid var(--ink);background:var(--card);
  padding:6px 2px;text-align:center;cursor:pointer;transition:.15s;
}
.prcell b{display:block;font-size:12px;color:var(--ink);font-weight:800}
.prcell s{display:block;font-size:10.5px;color:var(--ink-mute);text-decoration:none;margin-top:1px}
.prcell.tgt{border-color:var(--ink);background:var(--frog)}
.prcell.tgt b{color:var(--ink)}
.prcell.dead{opacity:.35}

/* 乐器页：搜索框 + 128 音色格子 */
.instsearch{width:100%;box-sizing:border-box;padding:9px 14px;border-radius:999px;
  background:var(--card);border:2px solid var(--ink);color:var(--ink);font-size:13px;
  margin-bottom:12px;outline:none;font-family:inherit;font-weight:600}
.instsearch::placeholder{color:var(--ink-mute);font-weight:500}
.instsearch:focus{background:var(--frog-soft)}
.instgrid{display:grid;grid-template-columns:repeat(4,1fr);gap:6px}
.instcell{border-radius:12px;border:1.5px solid var(--ink);background:var(--card);
  padding:7px 4px;text-align:center;cursor:pointer;transition:.15s}
.instcell b{display:block;font-size:11.5px;color:var(--ink);font-weight:600;line-height:1.3}
.instcell s{display:block;font-size:10px;color:var(--ink-mute);text-decoration:none}
.instcell:hover{background:var(--frog-soft)}
.instcell.on{border-color:var(--ink);background:var(--frog)}
.instcell.on b{color:var(--ink)}
@media (max-width:480px){.instgrid{grid-template-columns:repeat(3,1fr)}}

/* ---------- 日志 ---------- */
#logtxt{
  height:190px;overflow:auto;border-radius:14px;background:var(--milk);border:2px solid var(--ink);
  padding:9px 11px;font:11.5px/1.7 var(--f-mono);color:var(--ink-soft);
}
#logtxt div{white-space:pre-wrap;word-break:break-all}
#logtxt .tx{color:#8A6A00}
#logtxt .rx{color:#2F7D43}
#logtxt .er{color:#D93A3A}
#logtxt .sy{color:#6B57B8}

.netgrid{display:grid;grid-template-columns:1fr 1fr;gap:9px;margin-top:4px}
input[type=text],input[type=password]{
  width:100%;padding:10px 12px;border-radius:14px;background:var(--card);
  border:2px solid var(--ink);color:var(--ink);font-size:13px;font-family:inherit;outline:none;
}
input:focus{background:var(--frog-soft)}
.codetxt{font:11.5px/1.7 var(--f-mono);color:var(--ink-mute)}
details{font-size:12.5px;color:var(--ink-soft);line-height:1.75}
details summary{cursor:pointer;color:var(--ink);font-weight:800;padding:4px 0}
details ul{margin:8px 0 0 18px;padding:0}
details li{margin:5px 0}
</style>
</head>
<body>

<div class="top"><div class="topin">
  <div class="brand">
    <div class="logo" aria-hidden="true">
      <svg viewBox="16 2 88 92">
        <defs><radialGradient id="fgLogo" cx="38%" cy="28%" r="82%">
          <stop offset="0" stop-color="#FFE884"/><stop offset="55%" stop-color="#F8D060"/><stop offset="100%" stop-color="#E9B93A"/>
        </radialGradient></defs>
        <path d="M60 7 C46 7 39 19 37 33 C34 50 20 66 17 93 C14 126 33 149 60 149 C87 149 106 126 103 93 C100 66 86 50 83 33 C81 19 74 7 60 7 Z" fill="url(#fgLogo)" stroke="#1A1612" stroke-width="4" stroke-linejoin="round"/>
        <circle cx="45" cy="54" r="10" fill="#83CC73" stroke="#1A1612" stroke-width="3"/><circle cx="45" cy="54" r="5" fill="#1A1612"/>
        <circle cx="75" cy="54" r="10" fill="#83CC73" stroke="#1A1612" stroke-width="3"/><circle cx="75" cy="54" r="5" fill="#1A1612"/>
        <path d="M52 69 Q60 76 68 69" fill="none" stroke="#1A1612" stroke-width="3.2" stroke-linecap="round"/>
      </svg>
    </div>
    <div>奶蛙 MIDI 键盘<small class="codetxt" id="netChip">192.168.4.1</small></div>
  </div>
  <div class="lamps">
    <div class="lamp" id="dWifi"><i></i>WiFi</div>
    <div class="lamp" id="dWs"><i></i>连接</div>
    <div class="lamp" id="dStm"><i></i>STM32</div>
  </div>
</div></div>

<div class="tabs">
  <button class="on" data-tab="play">演奏</button>
  <button data-tab="lib">曲库</button>
  <button data-tab="game">游戏</button>
  <button data-tab="inst">乐器</button>
  <button data-tab="set">设置</button>
</div>

<div class="wrap">

<!-- ============ 演奏 ============ -->
<div class="pane on" id="pane-play">

  <div class="froghero">
    <svg class="frogbig" viewBox="0 0 120 160" aria-hidden="true">
      <defs><radialGradient id="fgBody" cx="38%" cy="28%" r="82%">
        <stop offset="0" stop-color="#FFE884"/><stop offset="55%" stop-color="#F8D060"/><stop offset="100%" stop-color="#E9B93A"/>
      </radialGradient></defs>
      <path d="M60 7 C46 7 39 19 37 33 C34 50 20 66 17 93 C14 126 33 149 60 149 C87 149 106 126 103 93 C100 66 86 50 83 33 C81 19 74 7 60 7 Z" fill="url(#fgBody)" stroke="#1A1612" stroke-width="4" stroke-linejoin="round"/>
      <ellipse cx="60" cy="112" rx="30" ry="26" fill="#FCEFC7" opacity=".9"/>
      <ellipse cx="37" cy="109" rx="9" ry="5.5" transform="rotate(-24 37 109)" fill="#8A7A3E" stroke="#1A1612" stroke-width="2.5"/>
      <ellipse cx="83" cy="109" rx="9" ry="5.5" transform="rotate(24 83 109)" fill="#8A7A3E" stroke="#1A1612" stroke-width="2.5"/>
      <circle cx="45" cy="54" r="10" fill="#83CC73" stroke="#1A1612" stroke-width="3"/><circle cx="45" cy="54" r="5" fill="#1A1612"/>
      <circle cx="75" cy="54" r="10" fill="#83CC73" stroke="#1A1612" stroke-width="3"/><circle cx="75" cy="54" r="5" fill="#1A1612"/>
      <path d="M52 69 Q60 76 68 69" fill="none" stroke="#1A1612" stroke-width="3.2" stroke-linecap="round"/>
    </svg>
    <div class="froghero-t">
      <b>点一下，就出声。</b>
      <span>奶蛙陪你弹 —— 网页、板子、音箱一起响</span>
    </div>
  </div>

  <div class="card">
    <h2>屏幕<em>OLED 镜像</em></h2>
    <div class="screen">
      <div class="glow"></div>
      <div class="scrrow">
        <div id="scrName">待机</div>
        <div id="scrPage"></div>
      </div>
      <div class="scrline"></div>
      <div id="scrHint">等 STM32 上报界面…</div>
      <div id="scrProgWrap" style="display:none;margin-top:11px">
        <div class="bar"><i id="scrProg"></i></div>
      </div>
    </div>
    <div class="hint">屏上显示的就是板子 OLED 那一屏。放曲子时这里出进度，弹琴时这里出刚按的音名。</div>
  </div>

  <div class="card">
    <h2>琴键<em id="keyInfo">C 大调 · 八度 5</em></h2>
    <div class="keys" id="keys"></div>
    <div class="hint" id="keyTip"></div>
  </div>

  <div class="card">
    <h2>参数<em>和旋钮双向同步</em></h2>
    <div class="grp">旋钮 1 页 · 音色 · 音域 · 音量</div>
    <div class="row"><label>乐器</label><input type="range" id="sIns" min="0" max="127" value="0"><span class="val" id="vIns">1 大钢琴</span></div>
    <div class="row"><label>八度</label><input type="range" id="sOct" min="1" max="7" value="5"><span class="val" id="vOct">5 (C4)</span></div>
    <div class="row"><label>大调</label><input type="range" id="sMaj" min="0" max="11" value="0"><span class="val" id="vMaj">C 大调</span></div>
    <div class="row"><label>音量</label><input type="range" id="sVol" min="0" max="127" value="125"><span class="val" id="vVol">125</span></div>
    <div class="warnbox">音量是芯片级总音量（SCI_VOL），<b>旋钮 1 转到第 4 档也能调</b>，两边改的是同一个值。</div>

    <div class="grp">旋钮 2 页 · 音效</div>
    <div class="row"><label>延音</label><button class="sw" id="bDam">关闭</button><span class="val" id="vDam">关闭</span></div>
    <div class="row"><label>力度</label><input type="range" id="sExp" min="0" max="127" value="100"><span class="val" id="vExp">100</span></div>
    <div class="hint">力度 = 按键触键轻重（NoteOn 音量），越大越响。混响/合唱/调制 VS1053 内置合成器不实现，已从界面移除。</div>
  </div>

</div>

<!-- ============ 曲库 ============ -->
<div class="pane" id="pane-lib">

  <div class="card player">
    <h2>MP3 播放器<em>声音从键盘音箱出</em></h2>
    <div class="pltop">
      <div id="mp3Name">未在播放</div>
      <div class="pill" id="mp3Br">--</div>
      <div class="pill" id="mp3State">空闲</div>
    </div>
    <div class="seekwrap">
      <input type="range" id="mp3Seek" min="0" max="1000" value="0" disabled>
      <div class="seekrow"><span id="mp3Time">--:-- / --:--</span><span id="mp3Size">--</span></div>
    </div>
    <div class="btnrow">
      <button class="btn primary" id="bMp3Play">从头播放</button>
      <button class="btn" id="bMp3Pause" disabled>暂停</button>
      <button class="btn" id="bMp3Stop">停止</button>
      <button class="btn ghost" id="bMp3Rw">-10s</button>
      <button class="btn ghost" id="bMp3Ff">+10s</button>
    </div>
    <div class="hint">进度条可以直接拖：松手才跳，拖动过程中不跟自动进度打架。
      拖动是"按字节偏移重开一段"，VS1053 会自己找下一个帧头，所以会有一声很短的顿。</div>
  </div>

  <div class="card">
    <h2>MP3 曲库<em id="mp3Info">读取中…</em></h2>
    <div class="btnrow" style="margin:0 0 11px">
      <button class="btn primary" id="bMp3Up">上传 .mp3</button>
      <button class="btn" id="bMp3Refresh">刷新</button>
      <input type="file" id="mp3In" accept=".mp3,audio/mpeg" multiple style="display:none">
    </div>
    <div class="hint" id="mp3Cap">读取容量…</div>
    <div class="upbar" id="mp3UpBar" style="display:none">
      <div class="uptrack"><div class="upfill" id="mp3UpFill"></div></div>
      <span class="uptxt" id="mp3UpTxt"></span>
      <button class="btn sm" id="bMp3Cancel">取消</button>
    </div>
    <div class="list" id="mp3songs"></div>
  </div>

  <div class="card">
    <h2>MIDI 曲库<em id="fsInfo">读取中…</em></h2>
    <div class="btnrow" style="margin:0 0 11px">
      <button class="btn primary" id="bUp">上传 .mid</button>
      <button class="btn" id="bRefresh">刷新</button>
      <input type="file" id="fileIn" accept=".mid,.midi" multiple style="display:none">
    </div>
    <div class="upbar" id="fsUpBar" style="display:none">
      <div class="uptrack"><div class="upfill" id="fsUpFill"></div></div>
      <span class="uptxt" id="fsUpTxt"></span>
      <button class="btn sm" id="bFsCancel">取消</button>
    </div>
    <div class="hint" id="midNow">未在播放</div>
    <div class="list" id="songs" style="margin-top:11px"></div>
  </div>

</div>

<!-- ============ 游戏 ============ -->
<div class="pane" id="pane-game">

  <div class="card listen-card">
    <div class="listen"><span class="lk-tag">按键监听</span>
    <span id="lastKey">还没收到按键 —— 试试板载键 / 电脑 1~0 / 触屏琴键</span></div>
  </div>

  <div class="card">
    <h2>钢琴块<em>键盘 / 触屏都能玩</em></h2>
    <div class="gamebar">
      <div class="score">
        <div><span>得分</span><br><b id="tScore">0</b></div>
        <div><span>连击</span><br><b id="tCombo">0</b></div>
        <div><span>最高</span><br><b id="tBest">0</b></div>
      </div>
      <div style="flex:1"></div>
      <button class="btn primary" id="bTiles">开始</button>
    </div>
    <div id="tilesWrap">
      <canvas id="tilesCv" height="420"></canvas>
      <div class="tilesover" id="tilesOver">
        <div><b>五列落下，到底线按下去</b>
        按板上键盘任意一行的同一列都算命中<br>网页琴键、板载键都行</div>
      </div>
    </div>
    <div class="hint">规则：方块中心进入判定线附近按对应列 +1 分，漏掉断连击。
      列号 = 键盘格号对 5 取余，所以第 1/6/11 格都是第 1 列。</div>
  </div>

  <div class="card">
    <h2>音高反应<em>+10 通关 / -5 失败</em></h2>
    <div class="gamebar">
      <div class="score">
        <div><span>得分</span><br><b id="pScore">0</b></div>
        <div><span>连对</span><br><b id="pStreak">0</b></div>
        <div><span>最高</span><br><b id="pBest">0</b></div>
      </div>
      <div style="flex:1"></div>
      <button class="btn primary" id="bPitch">开始</button>
    </div>
    <div class="pitch">
      <div id="pTarget">—</div>
      <div id="pSub">点开始，屏上出一个音，3 秒内按对就得分</div>
      <div class="tline"><i id="pTime"></i></div>
      <div class="goalbar"><span>目标 +10</span><span>失败 -5</span></div>
    </div>
    <div class="pitchref">
      <div class="prhead">按键 ⇄ 音高对照<em id="prHint">和目标音对照着找</em></div>
      <div class="prgrid" id="pRef"></div>
    </div>
    <div class="hint">音名按当前八度/大调算，和板上同一格永远是同一个音。
      按错或超时都 -1。想换难度就调八度和音量以外的参数。</div>
  </div>

</div>

<!-- ============ 乐器 ============ -->
<div class="pane" id="pane-inst">
  <div class="card">
    <h2>乐器<em>128 种 GM 音色，点选即换</em></h2>
    <input id="instSearch" class="instsearch" type="text" placeholder="搜索乐器名或编号，如：吉他 / 萨克斯 / 钢琴 / 25">
    <div class="instgrid" id="instGrid"></div>
    <div class="hint" id="instCount"></div>
  </div>
</div>

<!-- ============ 设置 ============ -->
<div class="pane" id="pane-set">

  <div class="card">
    <h2>调试<em>看协议在跑什么</em></h2>
    <div class="btnrow" style="margin:0 0 10px">
      <button class="btn" id="bHello">握手 HELLO</button>
      <button class="btn" id="bStatus">查状态</button>
      <button class="btn ghost" id="bClear">清空日志</button>
    </div>
    <div id="logtxt"></div>
  </div>

  <div class="card">
    <h2>说明</h2>
    <details open><summary>怎么开始</summary>
      <ul>
        <li>通电直接进弹奏，没有菜单，不用按 K1~K4。</li>
        <li>手机连热点 <b>MIDI-Keyboard / midi123456</b>，浏览器开 <b>192.168.4.1</b>，不需要外网。</li>
        <li>板上 3×5 全是琴键，和网页琴键完全等价，可以一起按。</li>
      </ul>
    </details>
    <details><summary>音名为什么和板子对得上</summary>
      <ul>
        <li>硬件算音高用 <b>12×八度 + 大调 + 音阶偏移</b>，15 个键是一个大调音阶，没有半音。</li>
        <li>网页发的不是音高，是"第几格"，由 STM32 现算，所以八度/大调一改两边一起变。</li>
        <li>想弹半音就改大调，比如改成 <b>Db</b>，原来的 C 位置就变 Db。</li>
      </ul>
    </details>
    <details><summary>屏上和网页怎么对应</summary>
      <ul>
        <li>OLED 第 1 页 = 上面「旋钮 1 页」：乐器、八度、大调、音量，加一行状态。</li>
        <li>OLED 第 2 页 = 「旋钮 2 页」：延音、力度，两行对位（混响/合唱/调制已删）。</li>
        <li>OLED 光标那条横线 = 这里标题里的「光标在 第X页 XX」。</li>
      </ul>
    </details>
    <details><summary>卡住了怎么办</summary>
      <ul>
        <li>一直显示「待机」：STM32 没上报，按「握手 HELLO」；还不行查接线和共地。</li>
        <li>曲库显示「文件系统未挂载」：烧录分区要选 <b>Custom</b>（工程自带 partitions.csv）。</li>
        <li>日志全是 CRC 错：波特率或接线，检查 PB10→GPIO17、PB11←GPIO18 有没有交叉。</li>
        <li>网页打不开：先看串口有没有 <code>[WEB] 请求网页</code>。没有就是手机没连上热点。</li>
      </ul>
    </details>
  </div>

</div>

</div><!-- /wrap -->

<script>
/* =========================================================================
 *  协议（必须与 STM32 的 link.h 一致）
 * ======================================================================= */
const SOF1 = 0xA5, SOF2 = 0x5A, VER = 0x01;
const T = {
  0x01:'MIDI_RAW',0x02:'NOTE',0x03:'PARAM_SET',0x04:'PARAM_RPT',0x05:'STATE',
  0x07:'KEY_NOTE',0x09:'UI_STATE',0x0A:'PLAYER',0x0B:'HELLO',0x0C:'DIAG',
  0x0D:'CH_PROG',0x0E:'PANIC',0x7F:'ACK'
};
const P = {INSTRUMENT:0,OCTAVE:1,MAJOR:2,DAMPER:3,MODULATION:4,REVERB:5,CHORUS:6,EXPRESSION:7,VOLUME:8};

function crc8(b){
  let c=0;
  for(let i=0;i<b.length;i++){ c^=b[i]; for(let k=0;k<8;k++) c=(c&0x80)?(((c<<1)^0x07)&0xFF):((c<<1)&0xFF); }
  return c;
}
let seq=0;
function build(type,pay){
  pay=pay||[];
  const body=[VER,type,seq++&0xFF,pay.length].concat(pay);
  return new Uint8Array([SOF1,SOF2].concat(body,[crc8(body)]));
}
let rxBuf=[];
function feed(bytes){
  for(let i=0;i<bytes.length;i++) rxBuf.push(bytes[i]);
  while(rxBuf.length>=2){
    if(rxBuf[0]!==SOF1||rxBuf[1]!==SOF2){ rxBuf.shift(); continue; }
    if(rxBuf.length<7) break;
    const len=rxBuf[5], total=7+len;
    if(rxBuf.length<total) break;
    const fr=rxBuf.slice(0,total);
    if(crc8(fr.slice(2,2+4+len))!==fr[total-1]){ log('er','CRC 错，丢弃 1 字节重找'); rxBuf.shift(); continue; }
    rxBuf.splice(0,total);
    onFrame(fr[3],Array.from(fr.slice(6,6+len)));
  }
}

/* =========================================================================
 *  音名表（与固件同序）
 * ======================================================================= */
const NOTE_NAMES=['C','C#','D','D#','E','F','F#','G','G#','A','A#','B'];
const SCALE=[0,2,4,5,7,9,11,12,14,16,17,19,21,23,24];
const MAJOR_NAMES=['C','Db','D','Eb','E','F','Gb','G','Ab','A','Bb','B'];
const OCT_NAMES=['C-1','C0','C1','C2','C3','C4','C5','C6','C7'];
const INST_NAMES=[
"1大钢琴","2明亮大钢琴","3电钢琴","4酒吧钢琴","5罗德电钢琴","6合唱电钢琴","7羽管键琴","8击弦古钢琴",
"9钢片琴","10钟琴","11音乐盒","12颤音琴","13马林巴","14木琴","15管钟","16扬琴",
"17拉杆风琴","18打击风琴","19摇滚风琴","20教堂管风琴","21簧风琴","22手风琴","23口琴","24探戈手风琴",
"25尼龙弦吉他","26钢弦吉他","27爵士电吉他","28清音电吉他","29闷音电吉他","30过载电吉他","31失真电吉他","32吉他泛音",
"33原声贝斯","34指弹电贝斯","35拨片电贝斯","36无品贝斯","37击勾贝斯","38双重击勾贝斯","39合成贝斯1","40合成贝斯2",
"41小提琴","42中提琴","43大提琴","44低音提琴","45震音弦乐","46拨奏弦乐","47管弦竖琴","48定音鼓",
"49弦乐合奏1","50弦乐合奏2","51合成弦乐1","52合成弦乐2","53合唱啊音","54人声哦音","55合成人声","56管弦乐齐奏",
"57小号","58长号","59大号","60弱音小号","61法国号","62铜管组","63合成铜管1","64合成铜管2",
"65高音萨克斯","66中音萨克斯","67次中音萨克斯","68上低音萨克斯","69双簧管","70英国管","71巴松管","72单簧管",
"73短笛","74长笛","75竖笛","76排箫","77瓶笛","78尺八","79口哨","80陶笛",
"81方波主音","82锯齿波主音","83吹管主音","84合唱主音","85Charang主音","86独奏主音","87五度主音","88贝斯加主音",
"89新时代pad","90温暖pad","91多重合音pad","92合唱pad","93弓弦pad","94金属pad","95光环pad","96扫掠pad",
"97雨声效果","98音轨效果","99水晶效果","100大气效果","101明亮效果","102妖精效果","103回声效果","104科幻效果",
"105西塔尔琴","106班卓琴","107三味线","108古筝","109卡林巴琴","110风笛","111提琴","112沙纳伊",
"113铃鼓","114阿果果","115钢鼓","116木鱼","117太鼓","118旋律通鼓","119合成鼓","120反向钹",
"121吉他滑弦噪声","122呼吸噪声","123海岸声","124鸟鸣","125电话铃声","126直升机声","127鼓掌声","128枪声"
];

let pIns=0,pOct=5,pMaj=0,pVol=125,pDam=0,pExp=100,pRev=0,pCho=0,pMod=0;
function noteOf(i){ return 12*pOct + pMaj + SCALE[i]; }
function noteName(n){ return NOTE_NAMES[n%12] + (Math.floor(n/12)-1); }

/* =========================================================================
 *  Tab
 * ======================================================================= */
document.querySelectorAll('.tabs button').forEach(function(b){
  b.addEventListener('click',function(){
    document.querySelectorAll('.tabs button').forEach(function(x){x.classList.remove('on')});
    b.classList.add('on');
    document.querySelectorAll('.pane').forEach(function(p){p.classList.remove('on')});
    document.getElementById('pane-'+b.dataset.tab).classList.add('on');
    if(b.dataset.tab==='game'){ resizeTiles(); }
  });
});

/* =========================================================================
 *  琴键
 * ======================================================================= */
const keyEls=[];
function buildKeys(){
  const box=document.getElementById('keys');
  box.innerHTML=''; keyEls.length=0;
  for(let i=0;i<15;i++){
    const k=document.createElement('div');
    k.className='key';
    k.innerHTML='<b></b><s></s>';
    const down=function(e){ e.preventDefault(); if(k.classList.contains('press')) return;
      try{ k.setPointerCapture(e.pointerId); }catch(_){}
      k.classList.add('press'); sendKeyNote(i,100,1); emitKey(i,1); };
    const up=function(e){ e.preventDefault(); if(!k.classList.contains('press')) return;
      k.classList.remove('press'); sendKeyNote(i,0,0); emitKey(i,0); };
    k.addEventListener('pointerdown',down);
    k.addEventListener('pointerup',up);
    k.addEventListener('pointercancel',up);
    /* 不绑 pointerleave：手指在键上轻微滑动不该把它弹起；
       有了 setPointerCapture，抬起/取消事件会稳定送回本元素 */
    box.appendChild(k); keyEls.push(k);
  }
  refreshKeys();
}
function refreshKeys(){
  for(let i=0;i<15;i++){
    keyEls[i].querySelector('b').textContent=noteName(noteOf(i));
    keyEls[i].querySelector('s').textContent=i+1;
  }
  document.getElementById('keyInfo').textContent=
    MAJOR_NAMES[pMaj]+' 大调 · 八度 '+pOct+' ('+OCT_NAMES[pOct]+')';
  markKeys();
  buildPitchRef();
  let bad=0; for(let i=0;i<15;i++) if(noteOf(i)>127) bad++;
  document.getElementById('keyTip').textContent = bad>0
    ? '注意：当前八度/大调下有 '+bad+' 个键超出 MIDI 音域（>127），板上按也不出声，降一个八度即可。'
    : '按板上键盘、点这里、用游戏判定，走的是同一套"第几格"。自动演奏时正在响的音会亮绿框。';
}
let lastAct=[];
function markKeys(){
  if(!keyEls.length) return;
  for(let i=0;i<15;i++) keyEls[i].classList.toggle('auto', lastAct.indexOf(noteOf(i))>=0);
}
function applyNotes(a){ lastAct=Array.isArray(a)?a:[]; markKeys(); }

/* =========================================================================
 *  收帧
 * ======================================================================= */
let lastRxTs=0, curPage=1, curCursor=0, curFlags=0, curScreen=0;
const CURSOR_NAME={1:['乐器','八度','大调','音量'],2:['延音','力度']};
const SCR={0:{n:'待机',h:'等 STM32 上报界面…'},8:{n:'弹奏中',h:'按琴键、按板上键盘都能弹'}};

function onFrame(type,pl){
  lastRxTs=Date.now(); setDot('dStm',true);
  let desc='';
  switch(type){
    case 0x04:
      pIns=pl[0];pOct=pl[1];pMaj=pl[2];pDam=pl[3];
      pMod=pl[4];pRev=pl[5];pCho=pl[6];pExp=pl[7];pVol=pl[8];
      syncParams();
      desc='音量='+pVol+' 八度='+pOct+' 大调='+MAJOR_NAMES[pMaj]+' 乐器='+(INST_NAMES[pIns]||pIns);
      break;
    case 0x05: desc='模式='+(pl[0]===0x21?'仅弹奏':'0x'+pl[0].toString(16)); break;
    case 0x07: emitKey(pl[0],pl[2]?1:0); return;   /* 物理按键：不进日志，直接喂游戏 */
    case 0x09: updateUiState(pl); desc='界面='+(SCR[pl[0]]||SCR[0]).n; break;
    case 0x0A: desc='播放 '+(['停止','播放中','暂停'][pl[0]])+' '+pl[1]+'%'; break;
    case 0x0C: desc='OLED '+(pl[0]?'在线':'离线'); break;
    case 0x7F: desc='应答 '+(T[pl[0]]||pl[0])+' → '+(pl[1]===0?'成功':'失败'); break;
    default: desc='';
  }
  log('rx',(T[type]||('0x'+type.toString(16)))+(desc?'  '+desc:''));
}

function updateUiState(pl){
  curScreen=pl[0]||0; curPage=pl[1]||1; curCursor=pl[2]||0; curFlags=pl[3]||0;
  const sc=SCR[curScreen]||SCR[0];
  const names=CURSOR_NAME[curPage]||[];
  const cn=names[curCursor]||'';
  document.getElementById('scrName').textContent=sc.n;
  document.getElementById('scrPage').textContent='P'+curPage+(cn?' · '+cn:'');
  document.getElementById('scrHint').textContent=sc.h;

  const playing=!!(curFlags&1), paused=!!(curFlags&2);
  const w=document.getElementById('scrProgWrap');
  if(playing||paused){
    w.style.display='block';
    /* 两套进度别混：MP3 是"字节/总字节"，MIDI 是"毫秒/总毫秒" */
    let pct=0;
    if(mp3Playing) pct = mp3Dur ? (mp3Pos*100/mp3Dur) : 0;
    else pct = plTotMs ? (plPosMs*100/plTotMs) : 0;
    document.getElementById('scrProg').style.width=Math.max(0,Math.min(100,pct))+'%';
  }else{
    w.style.display='none';
  }
}

/* =========================================================================
 *  参数同步
 * ======================================================================= */
const uiMap=[
  ['sIns','vIns',()=>pIns,v=>INST_NAMES[v]||v],
  ['sOct','vOct',()=>pOct,v=>v+' ('+OCT_NAMES[v]+')'],
  ['sMaj','vMaj',()=>pMaj,v=>MAJOR_NAMES[v]+' 大调'],
  ['sExp','vExp',()=>pExp,v=>v],
  ['sVol','vVol',()=>pVol,v=>v]
];
function syncParams(){
  uiMap.forEach(function(m){
    const el=document.getElementById(m[0]), lb=document.getElementById(m[1]);
    const v=m[2]();
    if(el&&document.activeElement!==el) el.value=v;
    if(lb) lb.textContent=m[3](v);
  });
  pDam=+pDam;
  const bd=document.getElementById('bDam');
  bd.classList.toggle('on',!!pDam);
  bd.textContent=pDam?'开启':'关闭';
  document.getElementById('vDam').textContent=pDam?'开启':'关闭';
  refreshKeys();
  refreshInstSel();
}

/* =========================================================================
 *  日志 + 状态灯
 * ======================================================================= */
const logBox=document.getElementById('logtxt');
function log(kind,msg){
  if(!logBox) return;
  const d=new Date();
  const t=String(d.getMinutes()).padStart(2,'0')+':'+String(d.getSeconds()).padStart(2,'0')+'.'+String(d.getMilliseconds()).padStart(3,'0');
  const line=document.createElement('div');
  line.className=kind; line.textContent=t+'  '+msg;
  logBox.appendChild(line);
  while(logBox.childNodes.length>260) logBox.removeChild(logBox.firstChild);
  logBox.scrollTop=logBox.scrollHeight;
}
function clearLog(){ logBox.innerHTML=''; }
function setDot(id,ok){ const el=document.getElementById(id); if(!el) return; el.classList.toggle('on',!!ok); el.classList.toggle('err',!ok); }

/* =========================================================================
 *  WebSocket
 * ======================================================================= */
let ws=null,wsReady=false,retry=0;
function connect(){
  const host=location.hostname||'192.168.4.1';
  ws=new WebSocket('ws://'+host+':81/');
  ws.binaryType='arraybuffer';
  ws.onopen=function(){ wsReady=true;retry=0;setDot('dWs',true);log('tx','WebSocket 已连接 → '+host+':81');sendHello(); };
  ws.onclose=function(){ wsReady=false;setDot('dWs',false);retry=Math.min(retry+1,6);const w=400*retry;log('er','WebSocket 断开，'+w+'ms 后重连');setTimeout(connect,w); };
  ws.onerror=function(){};
  ws.onmessage=function(ev){
    if(ev.data instanceof ArrayBuffer){ feed(new Uint8Array(ev.data)); return; }
    if(ev.data==='P') return;
    try{ const o=JSON.parse(ev.data);
      if(o&&o.pl) applyPlayer(o.pl);
      if(o&&o.act) applyNotes(o.act);
    }catch(e){}
  };
}
function send(bytes){ if(!wsReady){ log('er','还没连上，发送被丢弃'); return false; } ws.send(bytes); return true; }
function sendHello(){ if(send(build(0x0B,[]))) log('tx','HELLO'); }
function sendParam(id,v){ if(send(build(0x03,[id,v]))) log('tx','PARAM_SET #'+id+'='+v); }
function sendKeyNote(idx,vel,on){ send(build(0x07,[idx,pExp,on?1:0])); }

/* 通用上传：XMLHttpRequest 才能拿 onprogress 进度，fetch 拿不到；
   curXhr 供“取消”按钮 abort，后端收到 ABORTED 会自己删掉半截文件。

   ui = {bar,fill,txt,em}：进度条、填充、文字、卡片标题右侧那行小字。
   标题那行是兜底：就算浏览器没给 lengthComputable、或者竖屏下进度条被挤到
   看不见的地方，卡片标题上也会一直显示百分比，不会"没反应"。 */
let curXhr=null;
function upSetPct(ui,loaded,total,name,i,n){
  const pct=total?Math.round(loaded/total*100):0;
  if(ui.fill){ ui.fill.classList.remove('indet'); ui.fill.style.width=pct+'%'; }
  if(ui.txt)  ui.txt.textContent='上传 '+i+'/'+n+' · '+pct+'%';
  if(ui.em)   ui.em.textContent='上传 '+i+'/'+n+' · '+pct+'%';
  if(!total && ui.fill) ui.fill.classList.add('indet');
  return pct;
}
function uploadOne(url,f,ui,i,n,onDone){
  const fd=new FormData(); fd.append('f',f,f.name);
  const xhr=new XMLHttpRequest();
  curXhr=xhr;
  xhr.open('POST',url);
  xhr.upload.onprogress=function(e){
    if(e.lengthComputable) upSetPct(ui,e.loaded,e.total,f.name,i,n);
  };
  xhr.onload=function(){ curXhr=null; let t=''; try{t=xhr.responseText;}catch(_){} onDone(xhr.status===200,t); };
  xhr.onerror=function(){ curXhr=null; onDone(false,''); };
  xhr.onabort=function(){ curXhr=null; onDone(false,'__abort__'); };
  xhr.send(fd);
  /* 浏览器 1 秒还没回进度事件，先放滚动条纹，让人知道在传 */
  setTimeout(function(){ if(curXhr===xhr && ui.fill){ ui.fill.classList.add('indet'); } },900);
}
function abortUpload(){ if(curXhr){ curXhr.abort(); curXhr=null; } }
function abortUpload(){ if(curXhr){ curXhr.abort(); curXhr=null; } }

/* =========================================================================
 *  曲库 / 上传
 * ======================================================================= */
let songList=[],curSong='',plState=0,plTotMs=0,plPosMs=0;
function fmtMs(ms){ if(!ms||ms<0) return '--:--'; const s=Math.floor(ms/1000); return Math.floor(s/60)+':'+String(s%60).padStart(2,'0'); }
function fmtSec(s){ if(!s||s<0) return '--:--'; s=Math.floor(s); return Math.floor(s/60)+':'+String(s%60).padStart(2,'0'); }
function fmtSize(n){ if(!n) return '0 B'; if(n<1024) return n+' B'; if(n<1048576) return (n/1024).toFixed(1)+' K'; return (n/1048576).toFixed(1)+' M'; }
function post(url){ return fetch(url,{method:'POST'}).then(r=>r.json()); }

function loadSongs(){
  fetch('/api/list').then(r=>r.json()).then(function(j){
    if(!j.ok) return;
    songList=j.files||[];
    document.getElementById('fsInfo').textContent=fmtSize(j.free)+' 可用'+(j.fs?'':'（未挂载）');
    const box=document.getElementById('songs'); box.innerHTML='';
    if(!songList.length){ box.innerHTML='<div class="empty">曲库是空的，点「上传 .mid」放几首</div>'; return; }
    songList.forEach(function(f){
      const d=document.createElement('div');
      d.className='item'+(f.n===curSong?' on':'');
      const nm=document.createElement('span'); nm.className='nm';
      nm.textContent=f.n.replace(/\.(mid|midi)$/i,'');
      const sz=document.createElement('span'); sz.className='sz'; sz.textContent=fmtSize(f.s);
      const del=document.createElement('button'); del.textContent='×'; del.title='删除';
      del.addEventListener('click',function(e){ e.stopPropagation();
        if(!confirm('删掉《'+f.n+'》？')) return;
        post('/api/del?n='+encodeURIComponent(f.n)).then(loadSongs); });
      d.addEventListener('click',function(){ playSong(f.n); });
      d.appendChild(nm); d.appendChild(sz); d.appendChild(del);
      box.appendChild(d);
    });
  }).catch(function(e){ log('er','读取曲库失败：'+e); });
}

function playSong(name){
  log('tx','播放 MIDI《'+name+'》…');
  post('/api/play?n='+encodeURIComponent(name)).then(function(j){
    if(!j.ok){ log('er','播放失败：'+(j.e||'未知')); return; }
    curSong=j.n; plTotMs=j.ms; plPosMs=0; plState=1;
    log('rx','开始播放，'+j.evt+' 事件 / '+fmtMs(j.ms));
    refreshNp(); loadSongs();
  }).catch(function(e){ log('er','播放请求失败：'+e); });
}
function songCtl(a){ post('/api/ctl?a='+a).then(function(){ if(a==='stop'){ plState=0;plPosMs=0;refreshNp(); } }); }
function togglePause(){ if(plState===1) songCtl('pause'); else if(plState===2) songCtl('resume'); }

/* =========================================================================
 *  MP3：播放器 + 进度条拖动
 * ======================================================================= */
let mp3Timer=null, mp3Dur=0, mp3Pos=0, mp3Br=0, mp3Playing=false, mp3Paused=false;
let seeking=false, seekHold=0;

function loadMp3(){
  fetch('/api/mp3list').then(r=>r.json()).then(function(o){
    const box=document.getElementById('mp3songs'), info=document.getElementById('mp3Info');
    const cap=document.getElementById('mp3Cap');
    if(cap){
      const freeMB=((o.free||0)/1048576).toFixed(1);
      cap.textContent='剩余 '+freeMB+' MB · 约还能传 '+(o.est||0)+' 首（已预留 512KB 保护，不把盘塞满）';
    }
    if(!o.list||!o.list.length){
      box.innerHTML='<div class="empty">还没有 MP3，点「上传 .mp3」</div>';
      info.textContent='空'; return;
    }
    info.textContent=o.list.length+' 首';
    let h='';
    for(let i=0;i<o.list.length;i++){
      const s=o.list[i], n=s.n.replace(/'/g,"\\'");
      h+='<div class="item"><span class="nm" onclick="playMp3(\''+n+'\')">'+s.n+'</span>'+
         '<span class="sz">'+fmtSize(s.sz)+'</span>'+
         '<button title="试听（声音从手机出）" onclick="listenMp3(\''+n+'\')">&#9835;</button>'+
         '<button title="删除" onclick="delMp3(\''+n+'\')">&times;</button></div>';
    }
    box.innerHTML=h;
  }).catch(function(e){ log('er','读取 MP3 列表失败：'+e); });
}

/* 轮询播放进度。拖动进度条时先让路，否则手指还没松就被刷回去。 */
function pollMp3(){
  if(listenBusy) return;
  fetch('/api/mp3pos').then(r=>r.json()).then(function(o){
    mp3Playing=!!o.cur;
    mp3Paused=!!o.paused;
    mp3Dur=o.dur||0; mp3Pos=o.pos||0; mp3Br=o.br||0;

    document.getElementById('mp3Name').textContent=o.cur||'未在播放';
    document.getElementById('mp3Br').textContent=mp3Playing?(mp3Br+' kbps'):'--';
    document.getElementById('mp3Br').classList.toggle('on',mp3Playing);
    const st=document.getElementById('mp3State');
    st.textContent=mp3Playing?(mp3Paused?'暂停中':'播放中'):'空闲';
    st.classList.toggle('on',mp3Playing);
    const pb=document.getElementById('bMp3Pause');
    pb.textContent=mp3Paused?'继续':'暂停';
    pb.disabled=!mp3Playing;

    if(mp3Playing){
      const sec=o.sec||0;
      if(!seeking){
        document.getElementById('mp3Seek').value = mp3Dur?Math.floor(sec*1000/mp3Dur):0;
        document.getElementById('mp3Time').textContent=fmtSec(sec)+' / '+fmtSec(mp3Dur);
      }
      document.getElementById('mp3Size').textContent=fmtSize(mp3Pos)+' / '+fmtSize(o.tot);
      document.getElementById('mp3Seek').disabled=false;
      if(!mp3Timer) mp3Timer=setInterval(pollMp3,1000);
    }else{
      document.getElementById('mp3Seek').value=0;
      document.getElementById('mp3Seek').disabled=true;
      document.getElementById('mp3Time').textContent='--:-- / --:--';
      document.getElementById('mp3Size').textContent='--';
      if(mp3Timer){ clearInterval(mp3Timer); mp3Timer=null; }
    }
  }).catch(function(){});
}

function doSeek(sec){
  sec=Math.max(0,Math.round(sec));
  log('tx','跳到 '+fmtSec(sec)+' …');
  fetch('/api/mp3seek?sec='+sec).then(r=>r.json()).then(function(j){
    if(!j.ok){ log('er','跳转失败（没在播放？）'); }
    else { log('rx','已跳到 '+fmtSec(j.sec)); }
    seeking=false; setTimeout(pollMp3,300);
  }).catch(function(e){ log('er','跳转请求失败：'+e); seeking=false; });
}

let lastMp3='';
function playMp3(name){
  lastMp3=name;
  log('tx','MP3 → 键盘音箱：《'+name+'》');
  post('/api/mp3play?n='+encodeURIComponent(name)).then(function(j){
    if(j&&j.ok===0){ log('er','这个文件不是 MP3（可能是 AAC 改名），VS1053 放不了'); return; }
    setTimeout(pollMp3,400);
  }).catch(function(e){ log('er','请求失败：'+e); });
}
function stopMp3(){ post('/api/mp3ctl?a=stop').then(function(){ seeking=false; pollMp3(); }); }

/* 暂停：文件不关、位置不动，只停供码流；继续从原处接着放 */
function pauseMp3(){ post('/api/mp3ctl?a=pause').then(function(){ setTimeout(pollMp3,200); }); }
function resumeMp3(){ post('/api/mp3ctl?a=resume').then(function(){ setTimeout(pollMp3,200); }); }
function togglePause(){ mp3Paused ? resumeMp3() : pauseMp3(); }

/* 从头播放：再放一遍这首 */
function toggleMp3(){
  if(!lastMp3){ log('er','先点列表里的曲名开始播放'); return; }
  playMp3(lastMp3);
}
function delMp3(name){ if(!confirm('删掉《'+name+'》？')) return; post('/api/mp3del?n='+encodeURIComponent(name)).then(loadMp3); }

/* 试听（声音从手机出） */
let listenEl=null,listenName='',listenBusy=false;
function listenStop(){
  if(!listenEl) return;
  const a=listenEl; listenEl=null; listenName=''; listenBusy=false;
  try{ a.pause(); }catch(e){}
  a.removeAttribute('src'); try{ a.load(); }catch(e){}
  lastRxTs=Date.now();
}
function listenMp3(name){
  if(listenEl&&listenName===name){
    if(listenEl.paused){ const p=listenEl.play(); if(p&&p.catch) p.catch(function(e){ if(e.name!=='AbortError') log('er','试听失败：'+e.message); }); }
    else listenEl.pause();
    return;
  }
  listenStop();
  const a=new Audio(); a.preload='auto';
  a.src='/api/mp3file?n='+encodeURIComponent(name);
  listenEl=a; listenName=name; listenBusy=true;
  a.addEventListener('play',function(){ listenBusy=true; });
  a.addEventListener('pause',function(){ listenBusy=false; });
  a.addEventListener('ended',listenStop);
  a.addEventListener('error',function(){ log('er','试听失败：这个文件浏览器打不开（可能是 AAC 或已损坏）'); listenStop(); });
  const p=a.play();
  if(p&&p.catch) p.catch(function(e){ if(e.name==='AbortError') return; log('er','试听失败：'+e.message); listenStop(); });
  log('rx','手机试听《'+name+'》');
  setTimeout(function(){ if(listenEl===a&&a.paused&&a.currentTime===0) listenStop(); },12000);
}

function upMp3(files){
  if(!files.length) return;
  let i=0;
  const ui={ bar:document.getElementById('mp3UpBar'),
             fill:document.getElementById('mp3UpFill'),
             txt:document.getElementById('mp3UpTxt'),
             em:document.getElementById('mp3Info') };
  ui.bar.style.display='flex';
  /* 竖屏时卡片可能在屏幕外，先滚过去，保证进度条真的能被看到 */
  setTimeout(function(){ try{ ui.bar.scrollIntoView({block:'center',behavior:'smooth'}); }catch(_){} },60);
  const next=function(){
    if(i>=files.length){ ui.bar.style.display='none'; loadMp3(); return; }
    const f=files[i++];
    ui.fill.classList.remove('indet'); ui.fill.style.width='0%';
    ui.txt.textContent='上传 '+i+'/'+files.length+' · 0%';
    uploadOne('/api/mp3up',f,ui,i,files.length,function(ok,t){
      if(t==='__abort__'){ ui.bar.style.display='none'; loadMp3(); return; }
      log(ok?'rx':'er',(ok?'已存 ':'失败 ')+f.name); next();
    });
  };
  next();
}

/* =========================================================================
 *  播放器回环状态
 * ======================================================================= */
function applyPlayer(p){
  plState=p.s; plPosMs=p.ms||0; plTotMs=p.tot||0;
  if(p.n&&p.n!==curSong){ curSong=p.n; loadSongs(); }
  refreshNp();
}
function refreshNp(){
  const now=document.getElementById('midNow');
  if(!now) return;
  if(!curSong||plState===0){ now.textContent='未在播放'; }
  else {
    now.textContent = (plState===2?'已暂停 · ':'正在播放 · ') +
      curSong.replace(/\.(mid|midi)$/i,'') + '  ' + fmtMs(plPosMs) + ' / ' + fmtMs(plTotMs);
  }
  document.querySelectorAll('#songs .item').forEach(function(el){
    const t=el.querySelector('.nm').textContent;
    el.classList.toggle('on',!!curSong&&t===curSong.replace(/\.(mid|midi)$/i,''));
  });
}

/* =========================================================================
 *  游戏 1：钢琴块
 * ======================================================================= */
const GT={ run:false, cv:null, ctx:null, W:0,H:0, laneW:0, judgeY:0,
           notes:[], nextSpawn:0, gap:850, speed:160, score:0, combo:0, best:0,
           last:0, raf:0, held:[false,false,false,false,false] };

function resizeTiles(){
  const cv=document.getElementById('tilesCv');
  if(!cv) return;
  const wrap=cv.parentElement;
  const w=wrap.clientWidth || 320;
  const dpr=Math.min(window.devicePixelRatio||1,2);
  GT.W=w; GT.H=420;
  cv.width=Math.round(w*dpr); cv.height=Math.round(420*dpr);
  cv.style.height='420px';
  const ctx=cv.getContext('2d');
  ctx.setTransform(dpr,0,0,dpr,0,0);
  GT.cv=cv; GT.ctx=ctx;
  GT.laneW=w/5; GT.judgeY=GT.H-72;
  if(!GT.run) drawTiles();
}

function tilesStart(){
  const over=document.getElementById('tilesOver');
  if(GT.run){ GT.run=false; document.getElementById('bTiles').textContent='开始'; over.style.display='grid'; return; }
  resizeTiles();
  GT.run=true; GT.notes=[]; GT.score=0; GT.combo=0;
  GT.nextSpawn=performance.now()+420; GT.last=performance.now();
  over.style.display='none';
  document.getElementById('bTiles').textContent='结束';
  document.getElementById('tScore').textContent='0';
  document.getElementById('tCombo').textContent='0';
  GT.raf=requestAnimationFrame(tilesLoop);
  log('sy','钢琴块开始');
}

function tilesLoop(ts){
  if(!GT.run) return;
  const dt=Math.min(60,ts-GT.last)/1000; GT.last=ts;

  if(ts>=GT.nextSpawn){
    GT.notes.push({col:Math.floor(Math.random()*5), y:-40, hit:false});
    GT.nextSpawn=ts+GT.gap;
    if(GT.gap>460) GT.gap-=6;                 /* 越玩越密 */
  }

  for(let i=GT.notes.length-1;i>=0;i--){
    const n=GT.notes[i];
    n.y+=GT.speed*dt;
    if(!n.hit && n.y>GT.judgeY+70){ GT.notes.splice(i,1); GT.combo=0; document.getElementById('tCombo').textContent='0'; }
  }

  drawTiles();
  document.getElementById('tScore').textContent=GT.score;
  document.getElementById('tCombo').textContent=GT.combo;
  GT.raf=requestAnimationFrame(tilesLoop);
}

function drawTiles(){
  const ctx=GT.ctx; if(!ctx) return;
  ctx.clearRect(0,0,GT.W,GT.H);

  /* 列分隔 */
  for(let c=1;c<5;c++){
    ctx.fillStyle='rgba(26,22,18,.08)';
    ctx.fillRect(c*GT.laneW-0.5,0,1,GT.H);
  }
  /* 判定线 */
  ctx.fillStyle='rgba(26,22,18,.18)';
  ctx.fillRect(0,GT.judgeY-2,GT.W,4);
  ctx.fillStyle='rgba(26,22,18,.55)';
  ctx.fillRect(0,GT.judgeY-1,GT.W,2);
  /* 按下的列高亮 */
  for(let c=0;c<5;c++) if(GT.held[c]){
    ctx.fillStyle='rgba(255,216,61,.40)';
    ctx.fillRect(c*GT.laneW,GT.judgeY-90,GT.laneW,96);
  }
  /* 方块：平时奶蛙黄，快到底线变眼圈绿 */
  for(const n of GT.notes){
    if(n.hit) continue;
    const x=n.col*GT.laneW+6, w=GT.laneW-12, h=34;
    const near=Math.abs(n.y-GT.judgeY)<60;
    const g=ctx.createLinearGradient(0,n.y,0,n.y+h);
    if(near){ g.addColorStop(0,'#A6E38F'); g.addColorStop(1,'#6FBF5E'); }
    else { g.addColorStop(0,'#FFE573'); g.addColorStop(1,'#F5C518'); }
    ctx.fillStyle=g;
    ctx.beginPath(); ctx.roundRect?ctx.roundRect(x,n.y,w,h,9):ctx.rect(x,n.y,w,h); ctx.fill();
    ctx.strokeStyle=near?'#1A1612':'rgba(26,22,18,.55)';
    ctx.lineWidth=1.5; ctx.stroke();
  }
}

/* 按键进游戏：col = idx % 5 */
function tilesKey(col, on){
  GT.held[col]=!!on;
  if(!GT.run || !on) return;
  let best=-1, bestD=1e9;
  for(let i=0;i<GT.notes.length;i++){
    const n=GT.notes[i];
    if(n.hit||n.col!==col) continue;
    const d=Math.abs(n.y-GT.judgeY);
    if(d<bestD){ bestD=d; best=i; }
  }
  if(best>=0 && bestD<74){
    GT.notes[best].hit=true;
    GT.score++; GT.combo++;
    if(GT.combo>GT.best) GT.best=GT.combo;
    document.getElementById('tBest').textContent=GT.best;
    document.getElementById('tScore').textContent=GT.score;
    document.getElementById('tCombo').textContent=GT.combo;
    if(keyEls[col]) { keyEls[col].classList.add('hit'); setTimeout(function(){ keyEls[col].classList.remove('hit'); },260); }
  }
}

/* =========================================================================
 *  游戏 2：音高反应
 * ======================================================================= */
const GP={ run:false, score:0, streak:0, best:0, target:-1, tEnd:0, tStart:0,
           limit:3000, raf:0, locked:false, first:true };

function pitchStart(){
  if(GP.run){ GP.run=false; GP.target=-1; document.getElementById('bPitch').textContent='开始';
    document.getElementById('pSub').textContent='已结束，点「开始」重来'; markPitchRef(); return; }
  GP.run=true; GP.score=0; GP.streak=0; GP.locked=false; GP.first=true;
  document.getElementById('bPitch').textContent='结束';
  document.getElementById('pScore').textContent='0';
  document.getElementById('pStreak').textContent='0';
  document.getElementById('pTarget').textContent='…';
  document.getElementById('pSub').textContent='准备…';
  document.getElementById('pTime').style.width='100%';
  /* 先给 1.2s 缓冲再出题，避免一上来就 3 秒倒计时把人扣懵 */
  setTimeout(function(){ if(GP.run) pitchNext(); }, 1200);
  log('sy','音高反应开始');
}

/* 15 格 ⇄ 音高对照表：新手不用背键位，照着找就行。
   点一下会试发那个音（短按，由 STM32 那边保证最短发声时长）。 */
function buildPitchRef(){
  const box=document.getElementById('pRef');
  if(!box) return;
  box.innerHTML='';
  for(let i=0;i<15;i++){
    const d=document.createElement('div');
    d.className='prcell';
    const n=noteOf(i);
    const dead=(n>127);
    d.innerHTML='<b>'+noteName(n)+'</b><s>'+(dead?'超域':('第 '+(i+1)+' 格'))+'</s>';
    if(dead) d.classList.add('dead');
    d.addEventListener('pointerdown',function(e){
      e.preventDefault();
      if(dead) return;
      d.classList.add('tgt');
      sendKeyNote(i,100,1);
      setTimeout(function(){ sendKeyNote(i,0,0); if(GP.target!==i) d.classList.remove('tgt'); },120);
    });
    box.appendChild(d);
  }
  markPitchRef();
}
function markPitchRef(){
  const box=document.getElementById('pRef');
  if(!box) return;
  const cells=box.children;
  for(let i=0;i<cells.length;i++){
    cells[i].classList.toggle('tgt', GP.run && GP.target===i);
  }
}

/* =======================================================================
 *  乐器页：128 种 GM 音色列表 + 搜索，点格子直接换乐器
 * ======================================================================= */
function buildInstGrid(){
  const box=document.getElementById('instGrid');
  if(!box) return;
  box.innerHTML='';
  for(let i=0;i<128;i++){
    const d=document.createElement('div');
    d.className='instcell';
    d.dataset.idx=i;
    const name=INST_NAMES[i]||('乐器 '+(i+1));
    d.innerHTML='<b>'+name+'</b><s>#'+(i+1)+'</s>';
    d.addEventListener('click',function(){ selectInstrument(i); });
    box.appendChild(d);
  }
  const q=document.getElementById('instSearch');
  if(q) q.addEventListener('input',filterInst);
  filterInst();
  refreshInstSel();
}
function selectInstrument(i){
  pIns=i;
  sendParam(P.INSTRUMENT,i);
  document.getElementById('vIns').textContent=INST_NAMES[i]||i;
  refreshInstSel();
  syncParams();
  log('tx','换乐器 #'+(i+1)+' '+INST_NAMES[i]);
}
function filterInst(){
  const qEl=document.getElementById('instSearch');
  const box=document.getElementById('instGrid');
  const cnt=document.getElementById('instCount');
  if(!box) return;
  const q=qEl.value.trim().toLowerCase();
  let shown=0;
  const cells=box.children;
  for(let i=0;i<cells.length;i++){
    const name=(INST_NAMES[i]||'').toLowerCase();
    const num=String(i+1);
    const hit=!q || name.indexOf(q)>=0 || num.indexOf(q)>=0;
    cells[i].style.display=hit?'':'none';
    if(hit) shown++;
  }
  if(cnt) cnt.textContent='显示 '+shown+' / 128 种';
}
function refreshInstSel(){
  const box=document.getElementById('instGrid');
  if(!box) return;
  const cells=box.children;
  for(let i=0;i<cells.length;i++) cells[i].classList.toggle('on',i===pIns);
}

function pitchNext(){
  if(!GP.run) return;
  GP.target=Math.floor(Math.random()*15);
  GP.limit = GP.first ? 5000 : 3500;        /* 首题多给，后续正常 */
  GP.first=false;
  GP.tStart=performance.now(); GP.tEnd=GP.tStart+GP.limit; GP.locked=false;
  const n=noteOf(GP.target);
  document.getElementById('pTarget').textContent=noteName(n);
  document.getElementById('pSub').textContent='第 '+(GP.target+1)+' 格 · '+fmtSec(GP.limit/1000)+' 秒内按下';
  document.getElementById('pTime').style.width='100%';
  if(!GP.raf) GP.raf=requestAnimationFrame(pitchLoop);
  markPitchRef();
  /* 目标音出现时喇叭先响一下，给耳朵一个参照，300ms 后松开 */
  if(n<=127){
    sendKeyNote(GP.target,100,1);
    setTimeout(function(){ sendKeyNote(GP.target,0,0); },300);
  }
}

function pitchLoop(ts){
  if(!GP.run){ GP.raf=0; return; }
  if(GP.target<0){ GP.raf=requestAnimationFrame(pitchLoop); return; }   /* 准备期不判超时 */
  const left=GP.tEnd-ts;
  document.getElementById('pTime').style.width=Math.max(0,left/GP.limit*100)+'%';
  if(left<=0 && !GP.locked){ pitchJudge(-1); }
  GP.raf=requestAnimationFrame(pitchLoop);
}

function pitchJudge(idx){
  if(!GP.run||GP.locked) return;
  GP.locked=true;

  if(idx===GP.target){
    GP.score++; GP.streak++;
    if(GP.streak>GP.best) GP.best=GP.streak;
    document.getElementById('pSub').textContent='✓ 正确！';
  }else{
    GP.score--; GP.streak=0;
    document.getElementById('pSub').textContent=(idx<0?'✗ 超时':('✗ 按错（你按了第 '+(idx+1)+' 格）'))+' ，-1';
  }
  document.getElementById('pScore').textContent=GP.score;
  document.getElementById('pStreak').textContent=GP.streak;
  document.getElementById('pBest').textContent=GP.best;

  if(GP.score>=10){ pitchEnd('win'); return; }
  if(GP.score<=-5){ pitchEnd('lose'); return; }
  setTimeout(function(){ if(GP.run) pitchNext(); }, 220);
}

function pitchEnd(kind){
  GP.run=false; GP.raf=0; GP.target=-1;
  document.getElementById('bPitch').textContent='开始';
  document.getElementById('pTarget').textContent = kind==='win'?'通关':'失败';
  document.getElementById('pSub').textContent = kind==='win'
    ? '拿到 +10，挑战成功。再来一局？' : '-5，挑战失败。降难度：把八度调低一点';
  document.getElementById('pTime').style.width='0%';
  markPitchRef();
  log(kind==='win'?'rx':'er', kind==='win'?'音高反应通关':'音高反应失败');
}

/* 统一按键入口：网页琴键、板载键、电脑键盘都走这里 */
function emitKey(idx,on){
  idx=+idx; on=+on;
  if(!Number.isFinite(idx)||idx<0||idx>14) return;

  /* 按键监听条：任何一路按下都立刻显示，用来判断键盘链路通不通 */
  const lk=document.getElementById('lastKey');
  if(lk){
    lk.textContent = on
      ? ('第 '+(idx+1)+' 格 · '+noteName(noteOf(idx))+' · 按下')
      : ('第 '+(idx+1)+' 格 · 抬起');
    lk.style.color = on ? '#2F7D43' : '#948876';
  }

  tilesKey(idx%5,on);
  if(on) pitchJudge(idx);
}

/* =========================================================================
 *  绑定
 * ======================================================================= */
function bindSlider(id,pid,fn){
  const s=document.getElementById(id);
  s.addEventListener('input',function(){ fn(s.value); });
  s.addEventListener('change',function(){ sendParam(pid,parseInt(s.value,10)); });
}
bindSlider('sIns',P.INSTRUMENT,v=>{document.getElementById('vIns').textContent=INST_NAMES[v]||v;});
bindSlider('sOct',P.OCTAVE,   v=>{document.getElementById('vOct').textContent=v+' ('+OCT_NAMES[v]+')';});
bindSlider('sMaj',P.MAJOR,    v=>{document.getElementById('vMaj').textContent=MAJOR_NAMES[v]+' 大调';});
bindSlider('sExp',P.EXPRESSION,v=>{document.getElementById('vExp').textContent=v;});
bindSlider('sVol',P.VOLUME,   v=>{document.getElementById('vVol').textContent=v;});

document.getElementById('bDam').addEventListener('click',function(){ sendParam(P.DAMPER,pDam?0:1); });

/* 进度条：拖动时先记住，松手才发 seek。
   change 只有"值真变了"才触发，纯点一下不拖就会把 seeking 卡死，
   所以还要用 pointerup + seekPend 兜一层。 */
(function(){
  const el=document.getElementById('mp3Seek');
  const t=document.getElementById('mp3Time');
  let seekPend=false;

  el.addEventListener('pointerdown',function(){ seeking=true; seekPend=false; });
  el.addEventListener('input',function(){
    seeking=true; seekPend=true;
    if(mp3Dur) t.textContent=fmtSec(mp3Dur*el.value/1000)+' / '+fmtSec(mp3Dur);
  });
  el.addEventListener('change',function(){
    seekPend=false;
    if(mp3Dur) doSeek(mp3Dur*el.value/1000); else seeking=false;
  });
  el.addEventListener('pointerup',function(){
    /* 没拖动就只算碰了一下，别让自动进度一直停着 */
    if(!seekPend) seeking=false;
  });
})();

document.getElementById('bMp3Play').addEventListener('click',toggleMp3);
document.getElementById('bMp3Pause').addEventListener('click',togglePause);
document.getElementById('bMp3Stop').addEventListener('click',stopMp3);
document.getElementById('bMp3Rw').addEventListener('click',function(){ if(mp3Dur) doSeek(Math.max(0,mp3Dur*(+document.getElementById('mp3Seek').value/1000)-10)); });
document.getElementById('bMp3Ff').addEventListener('click',function(){ if(mp3Dur) doSeek(Math.min(mp3Dur,mp3Dur*(+document.getElementById('mp3Seek').value/1000)+10)); });
document.getElementById('bMp3Up').addEventListener('click',function(){ document.getElementById('mp3In').click(); });
document.getElementById('bMp3Refresh').addEventListener('click',loadMp3);
document.getElementById('mp3In').addEventListener('change',function(){ upMp3(this.files); this.value=''; });
document.getElementById('bMp3Cancel').addEventListener('click',abortUpload);
document.getElementById('bFsCancel').addEventListener('click',abortUpload);

document.getElementById('bUp').addEventListener('click',function(){ document.getElementById('fileIn').click(); });
document.getElementById('bRefresh').addEventListener('click',loadSongs);
document.getElementById('fileIn').addEventListener('change',function(){
  const files=Array.from(this.files||[]); if(!files.length) return;
  let i=0;
  const ui={ bar:document.getElementById('fsUpBar'),
             fill:document.getElementById('fsUpFill'),
             txt:document.getElementById('fsUpTxt'),
             em:document.getElementById('fsInfo') };
  const btn=document.getElementById('bUp');
  ui.bar.style.display='flex'; btn.disabled=true;
  setTimeout(function(){ try{ ui.bar.scrollIntoView({block:'center',behavior:'smooth'}); }catch(_){} },60);
  (function next(){
    if(i>=files.length){ ui.bar.style.display='none'; btn.disabled=false; btn.textContent='上传 .mid';
      document.getElementById('fileIn').value=''; loadSongs(); return; }
    const f=files[i++];
    ui.fill.classList.remove('indet'); ui.fill.style.width='0%';
    ui.txt.textContent='上传 '+i+'/'+files.length+' · 0%';
    uploadOne('/api/upload',f,ui,i,files.length,function(ok,t){
        if(t==='__abort__'){ ui.bar.style.display='none'; btn.disabled=false; btn.textContent='上传 .mid'; return; }
        let name=f.name,okf=ok;
        try{ const j=JSON.parse(t); if(j){ okf=!!j.ok; name=j.n||name; } }catch(_){}
        log(okf?'rx':'er',(okf?'已存 ':'失败 ')+name); next();
      });
  })();
});

document.getElementById('bTiles').addEventListener('click',tilesStart);
document.getElementById('bPitch').addEventListener('click',pitchStart);
document.getElementById('bHello').addEventListener('click',sendHello);
document.getElementById('bStatus').addEventListener('click',function(){ fetch('/api/status').then(r=>r.json()).then(function(o){ log('sy','WS '+o.ws_clients+' 端 · RSSI '+o.rssi+' · 运行 '+Math.floor(o.uptime_ms/1000)+'s'); }); });
document.getElementById('bClear').addEventListener('click',clearLog);

/* 物理键盘：电脑上直接弹 —— 1..0 / q..p 映射 15 格，方便不开手机也能试 */
const PC_KEYS='1234567890qwertyuiop'.slice(0,15);
let pcDown={};
window.addEventListener('keydown',function(e){
  if(e.repeat) return;
  if(document.activeElement && /INPUT|TEXTAREA/.test(document.activeElement.tagName)) return;
  const i=PC_KEYS.indexOf(e.key.toLowerCase());
  if(i<0) return;
  if(pcDown[i]) return;
  pcDown[i]=1; emitKey(i,1); sendKeyNote(i,100,1);
  if(keyEls[i]) keyEls[i].classList.add('press');
});
window.addEventListener('keyup',function(e){
  const i=PC_KEYS.indexOf(e.key.toLowerCase());
  if(i<0) return;
  pcDown[i]=0; emitKey(i,0); sendKeyNote(i,0,0);
  if(keyEls[i]) keyEls[i].classList.remove('press');
});
/* 切窗、失焦、点到别处都可能把 keyup 丢掉，导致某个键卡在"已按下"
   再也按不动。失焦时把按下状态全清掉，下次按重新开始。 */
window.addEventListener('blur',function(){
  for(const k in pcDown) pcDown[k]=0;
  pcDown={};
});
window.addEventListener('resize',function(){ resizeTiles(); });

/* =========================================================================
 *  启动
 * ======================================================================= */
buildKeys(); buildInstGrid(); syncParams(); setDot('dWifi',true); connect();
loadSongs(); loadMp3(); resizeTiles();

setInterval(function(){ if(listenBusy) return; if(Date.now()-lastRxTs>2500) setDot('dStm',false); },500);
setInterval(function(){ if(mp3Playing) pollMp3(); },5000);
window.addEventListener('beforeunload',function(){ if(ws&&wsReady) ws.close(); });

log('sy','页面已加载，正在连接 WebSocket…');
</script>
</body>
</html>

)rawliteral";

#endif
