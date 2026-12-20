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
<!--
  奶蛙 MIDI 键盘控制台（单文件发布版）
  为便于 ESP32 内置与 GitHub Pages 直接部署，CSS 与 JS 均内嵌在本文件中。
  源码按「样式 → 页面结构 → 协议/链路 → 琴键与参数 → 曲库 → 游戏 → 开机动画 → 旋律跟弹」分区，
  修改本文件后请执行 ESP32/tools/gen_web_page.ps1 重新生成 web_page.h。
-->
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
.logo{width:38px;height:38px;flex:none;display:block}
.logo img{display:block;width:100%;height:100%;object-fit:contain}
.brand small{display:block;font-weight:600;font-size:11px;color:var(--ink-mute);letter-spacing:0}
.lamps{display:flex;gap:6px;flex:none}
.lamp{
  display:flex;align-items:center;gap:5px;font-size:11px;font-weight:700;color:var(--ink-mute);
  padding:4px 9px;border-radius:999px;background:var(--card);border:1.5px solid var(--ink);
}
.lamp i{width:9px;height:9px;border-radius:50%;background:#D9CFBA;border:1.5px solid var(--ink);transition:.25s}
.lamp.on i{background:var(--eye-g);box-shadow:0 0 0 2px rgba(131,204,115,.35)}
.lamp.err i{background:var(--tongue);box-shadow:0 0 0 2px rgba(255,77,77,.28)}
.lamp.wait i{background:#E8A33D;box-shadow:0 0 0 2px rgba(232,163,61,.32)}
.lamp.on{color:var(--ink);background:var(--frog-soft)}
/* 蓝牙连接按钮：跟状态灯同款外形，但它是可点的 */
button.lamp{font-family:inherit;cursor:pointer;appearance:none}
button.lamp:active{transform:translateY(1px)}
button.lamp.on{color:var(--ink)}
@media (max-width:400px){.lamp{padding:4px 7px;gap:4px;font-size:10.5px}.lamps{gap:4px}.brand{font-size:15px}}
/* 窄屏（红米这类 360px 宽手机）：4 颗状态灯 + 长标题一行塞不下，标题会被挤成
   “MIDI 键 / 盘”两行、把 BLE 小字顶到 tab 栏上。这里把 logo 让出来、压缩灯胶囊、
   标题强制单行，保证顶栏还是 58px 一行不折。 */
@media (max-width:440px){
  .topin{gap:6px;padding:0 8px}
  .logo{width:28px;height:28px;flex:none}   /* 奶龙要留着，只是缩一圈，别藏起来 */
  .brand{gap:4px;font-size:13.5px;letter-spacing:0}
  .brand>div{min-width:0;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
  .brand small{font-size:10px}
  .lamps{gap:2px}
  .lamp{padding:3px 5px;gap:2px;font-size:9.5px}
  .lamp i{width:7px;height:7px;border-width:1px}
}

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
.froghero .frogbig{width:66px;height:80px;flex:none;display:block;object-fit:contain;position:relative;z-index:1;
  animation:fvWave 3.4s ease-in-out infinite}
@keyframes fvWave{0%,100%{transform:translateY(0) rotate(-4deg)}25%{transform:translateY(-3px) rotate(5deg)}
  50%{transform:translateY(0) rotate(-4deg)}75%{transform:translateY(-3px) rotate(5deg)}}
@media (prefers-reduced-motion:reduce){.froghero .frogbig{animation:none}}
.froghero-t{position:relative;z-index:1;min-width:0}
.froghero-t b{display:block;font-size:17px;font-weight:900;line-height:1.25;letter-spacing:.3px}
.froghero-t span{display:block;font-size:12.5px;color:var(--ink-soft);margin-top:2px}

/* ---------- 奶氏家族：抠图吉祥物，打散嵌在页面各个部分 ---------- */
.fv{display:block;flex:none;object-fit:contain;cursor:pointer;user-select:none;
  -webkit-tap-highlight-color:transparent;transform-origin:50% 90%;will-change:transform}
.fv:not([src]){opacity:0}
.fv-logo{width:100%;height:100%;animation:fvBreathe 3.8s ease-in-out infinite}
@keyframes fvBreathe{0%,100%{transform:scale(1)}50%{transform:scale(1.07,1.04)}}
.fv-h2{width:30px;height:30px;margin-left:2px}
.fv-right{margin-left:auto}
/* 屏幕角落探头 */
.fv-peek{position:absolute;right:10px;top:0;height:46px;width:auto;z-index:2;animation:fvPeek 3.6s ease-in-out infinite}
@keyframes fvPeek{0%,100%{transform:translateY(-38%)}45%,70%{transform:translateY(2%)}}
/* 各卡片小动作 */
.fv-bounce{animation:fvBounce 1.5s ease-in-out infinite}
@keyframes fvBounce{0%,100%{transform:translateY(0)}45%{transform:translateY(-4px)}60%{transform:translateY(0)}70%{transform:translateY(-1.5px)}80%{transform:translateY(0)}}
.fv-pump{animation:fvPump 2.2s ease-in-out infinite}
@keyframes fvPump{0%,100%{transform:scale(1)}50%{transform:scale(1.09,.93)}}
.fv-float{animation:fvFloat 3.2s ease-in-out infinite}
@keyframes fvFloat{0%,100%{transform:translateY(0) rotate(-5deg)}50%{transform:translateY(-5px) rotate(5deg)}}
.fv-wag{animation:fvWag 1.1s ease-in-out infinite}
@keyframes fvWag{0%,100%{transform:rotate(-7deg)}25%{transform:rotate(7deg)}50%{transform:rotate(-7deg)}75%{transform:rotate(7deg)}}
.fv-nap{animation:fvNap 4s ease-in-out infinite}
@keyframes fvNap{0%,100%{transform:scale(1)}50%{transform:scale(1.05,.95) translateY(1px)}}
.fv-peck{animation:fvPeck 1.8s ease-in-out infinite}
@keyframes fvPeck{0%,62%,100%{transform:rotate(0)}72%{transform:rotate(-12deg) translateY(1px)}82%{transform:rotate(5deg)}90%{transform:rotate(0)}}
.fv-perk{width:36px;height:36px;margin-left:auto;animation:fvPerk 4.2s ease-in-out infinite}
@keyframes fvPerk{0%,42%,100%{transform:rotate(0)}50%{transform:rotate(-9deg)}58%{transform:rotate(6deg)}66%{transform:rotate(-4deg)}74%{transform:rotate(0)}}
.fv-hop{animation:fvHop 1.4s ease-in-out infinite}
@keyframes fvHop{0%,100%{transform:translateY(0) scaleY(1)}12%{transform:translateY(0) scaleY(.92)}38%{transform:translateY(-9px) scaleY(1.06)}60%{transform:translateY(0) scaleY(.94)}72%{transform:translateY(0) scaleY(1)}}
.fv-look{animation:fvLook 4.5s ease-in-out infinite}
@keyframes fvLook{0%,100%{transform:rotate(0)}18%,42%{transform:rotate(-8deg)}60%,82%{transform:rotate(7deg)}}
.fv-shine{animation:fvShine 2.8s ease-in-out infinite}
@keyframes fvShine{0%,100%{filter:drop-shadow(0 0 0 rgba(255,205,40,0));transform:scale(1)}50%{filter:drop-shadow(0 0 7px rgba(255,195,0,.9));transform:scale(1.06)}}
.fv-wobble{animation:fvWobble 2.4s ease-in-out infinite}
@keyframes fvWobble{0%,100%{transform:rotate(0) skewX(0)}20%{transform:rotate(-4deg) skewX(-3deg)}40%{transform:rotate(3deg) skewX(2deg)}60%{transform:rotate(-2deg) skewX(-1deg)}80%{transform:rotate(2deg) skewX(1deg)}}
.fv-sway{animation:fvSway 2.8s ease-in-out infinite}
@keyframes fvSway{0%,100%{transform:rotate(-5deg)}50%{transform:rotate(5deg)}}
.fv-cheer{animation:fvCheer 2s ease-in-out infinite}
@keyframes fvCheer{0%,100%{transform:translateY(0) rotate(0)}25%{transform:translateY(-3px) rotate(-5deg)}50%{transform:translateY(0) rotate(0)}75%{transform:translateY(-3px) rotate(5deg)}}
/* 一次性动作：点一下 / 按键 / 得分时触发 */
.fv-hop-once{animation:fvHopOnce .5s cubic-bezier(.3,1.4,.5,1)!important}
@keyframes fvHopOnce{0%{transform:translateY(0) scale(1)}32%{transform:translateY(-10px) scale(1.04,1.09)}62%{transform:translateY(0) scale(1.07,.92)}100%{transform:none}}
.fv-jump-once{animation:fvJumpOnce .45s ease!important}
@keyframes fvJumpOnce{0%{transform:none}35%{transform:translateY(-8px) rotate(-7deg)}70%{transform:translateY(0) rotate(5deg)}100%{transform:none}}
.fv-wig-once{animation:fvWigOnce .5s ease!important}
@keyframes fvWigOnce{0%,100%{transform:none}20%{transform:rotate(-10deg)}45%{transform:rotate(9deg)}70%{transform:rotate(-5deg)}}
@media (prefers-reduced-motion:reduce){.fv{animation:none!important}}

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
.scrrow{position:relative;display:flex;align-items:baseline;gap:10px;padding-right:44px}
#scrName{font-size:19px;font-weight:800;letter-spacing:1px;color:var(--frog)}
#scrPage{margin-left:auto;font-size:11px;color:var(--ink-mute);font-variant-numeric:tabular-nums}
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
.player.playing .fv-float{animation-duration:1.15s}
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
.listen .fv{width:36px;height:36px}
.lk-tag{flex:none;font-size:11px;letter-spacing:1px;color:var(--ink);background:var(--frog);
  border:1.5px solid var(--ink);padding:2px 9px;border-radius:999px;font-weight:800}
#lastKey{flex:1;min-width:0;font-variant-numeric:tabular-nums;transition:color .15s}
.score span{font-size:11px;color:var(--ink-mute)}
.score b{font-size:19px;color:var(--ink)}
.seg{display:flex;gap:4px;background:var(--card);border:1.5px solid var(--ink);border-radius:999px;padding:3px}
.seg button{border:0;background:transparent;font:inherit;font-size:12.5px;font-weight:700;color:var(--ink-mute);
  padding:3px 11px;border-radius:999px;cursor:pointer;transition:.12s}
.seg button.on{background:var(--frog);color:var(--ink);box-shadow:0 2px 0 var(--ink)}
/* ---------- 节奏模仿：拍点格 ---------- */
.rbeats{display:flex;gap:8px;justify-content:center;flex-wrap:wrap;margin-top:16px}
.rbeat{width:34px;height:34px;border-radius:10px;border:2px solid var(--ink);background:var(--card);
  display:grid;place-items:center;font-size:13px;font-weight:800;color:var(--ink-mute);transition:.12s}
.rbeat.rest{border-style:dashed}
.rbeat.on{background:var(--frog);color:var(--ink);transform:scale(1.12)}
.rbeat.ok{background:#E9F6E4;color:#2F7D43;border-color:#2F7D43}
.rbeat.bad{background:#FBDDDD;color:#D93A3A;border-color:#D93A3A}
.prcell.got{background:var(--frog-soft)}
.prcell.ans{background:var(--frog);color:var(--ink)}
.pitch{
  position:relative;
  display:grid;place-items:center;text-align:center;padding:22px 10px;
  border-radius:16px;background:var(--frog-soft);
  border:2px solid var(--ink);
  box-shadow:0 3px 0 var(--ink);
}
.pitch .fv{position:absolute;right:8px;top:4px;height:44px;width:44px}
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
.prcell.dead{opacity:.35}

/* 乐器页：搜索框 + 128 音色格子 */
.instsearch{width:100%;box-sizing:border-box;padding:9px 14px;border-radius:999px;
  background:var(--card);border:2px solid var(--ink);color:var(--ink);font-size:13px;
  margin-bottom:12px;outline:none;font-family:inherit;font-weight:600}
.instsearch::placeholder{color:var(--ink-mute);font-weight:500}
.instsearch:focus{background:var(--frog-soft)}
.searchwrap{position:relative;margin-bottom:12px}
.searchwrap .instsearch{margin-bottom:0;padding-right:48px}
.searchwrap .fv{position:absolute;right:12px;bottom:3px;height:30px;width:30px}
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

/* ---------- 开机动画：预抠像奶蛙帧序列画在 canvas 上（透明无边框、无 video 控件），点按任意处关闭 ---------- */
.boot-fx{
  position:fixed;inset:0;z-index:200;display:flex;flex-direction:column;
  align-items:center;justify-content:center;gap:10px;overflow:hidden;
  /* 与蓝牙线上版（.bootfx-lite）同一套奶黄渐变背景，WiFi 热点页开机也是整屏黄色开场 */
  background:radial-gradient(circle at 50% 42%,#FFF4C4 0%,#FFE066 38%,#FFD23D 100%);
  cursor:pointer;transition:opacity .4s ease;
}
.boot-fx.hide{opacity:0;pointer-events:none}
.boot-cv{
  width:min(42vw,180px);height:auto;aspect-ratio:300/480;display:block;
  background:transparent;pointer-events:none;
  filter:drop-shadow(0 12px 20px rgba(26,22,18,.22));
  opacity:0;transform:scale(.88);
  transition:opacity .26s ease,transform .36s cubic-bezier(.2,1.5,.4,1);
}
.boot-cv.in{opacity:1;transform:scale(1)}
.boot-thumb{
  width:min(42vw,180px);height:auto;aspect-ratio:300/480;display:block;
  background:transparent;pointer-events:none;
  filter:drop-shadow(0 12px 20px rgba(26,22,18,.22));
}
.boot-thumb.hidden{display:none}
.boot-skip{font-size:12px;color:#6B5A3A;font-weight:600;pointer-events:none}
.boot-bar{width:120px;height:10px;border:2px solid #2C231A;border-radius:999px;background:#FFFCF2;overflow:hidden;box-shadow:0 3px 0 #2C231A;pointer-events:none}
.boot-bar i{display:block;height:100%;width:0;background:#FFD23D}

/* 浏览器不支持 Web Bluetooth 时的引导面板：替代以前那个只有一句“请用 Chrome”的 alert */
#bleHelp{position:fixed;inset:0;z-index:300;display:none;align-items:center;justify-content:center;padding:16px;background:rgba(26,22,18,.5)}
#bleHelp.show{display:flex}
#bleHelp .bh-card{width:100%;max-width:380px;max-height:86vh;overflow:auto;background:var(--card);border:2px solid var(--ink);border-radius:18px;box-shadow:0 6px 0 var(--ink);padding:16px 16px 12px;font-size:13px;line-height:1.65}
#bleHelp h3{margin:0 0 4px;font-size:16px}
#bleHelp .bh-who{color:var(--ink-mute);font-size:12px;margin-bottom:8px}
#bleHelp .bh-tip{margin:0 0 6px;padding:7px 10px;border-radius:10px;background:var(--frog-soft);border:1.5px dashed var(--ink);font-size:12.5px;display:none}
#bleHelp .bh-tip.show{display:block}
#bleHelp .bh-opt{border:1.5px solid var(--ink);border-radius:12px;padding:9px 11px;margin:8px 0;background:var(--card)}
#bleHelp .bh-opt.hot{background:var(--frog-soft)}
#bleHelp .bh-opt b{display:block;margin-bottom:2px}
#bleHelp code{font-family:inherit;font-weight:700;background:#fff;border:1px solid var(--ink);border-radius:6px;padding:0 4px}
#bleHelp .bh-btn{display:flex;gap:8px;margin-top:10px}
#bleHelp button{flex:1;appearance:none;font-family:inherit;font-size:13px;font-weight:700;padding:9px 8px;border:2px solid var(--ink);border-radius:999px;background:var(--frog);color:var(--ink);cursor:pointer}
#bleHelp button.ghost{background:var(--card)}
#bleHelp button:active{transform:translateY(1px)}

/* ---------- OLED 镜像里的参数行（和板子 OLED 逐行对应） ---------- */
.scrlines{position:relative;font-size:12.5px;color:#CFC4AE;line-height:1.75;margin-top:8px;font-family:var(--f-mono)}
.scrlines .cur{color:var(--frog);font-weight:700}
/* ---------- 乐器分类 chips ---------- */
.instcats{display:flex;gap:6px;overflow-x:auto;padding:2px 2px 9px;margin:0 -2px;-webkit-overflow-scrolling:touch}
.instcats button{flex:none;appearance:none;border:1.5px solid var(--ink);background:var(--card);color:var(--ink-soft);
  font:inherit;font-size:12px;font-weight:800;padding:4px 12px;border-radius:999px;cursor:pointer}
.instcats button.on{background:var(--frog);color:var(--ink);box-shadow:0 2px 0 var(--ink)}
/* ---------- 旋律跟弹 ---------- */
.songchips{display:flex;gap:6px;flex-wrap:wrap;margin:0 0 10px}
.songchips button{appearance:none;border:1.5px solid var(--ink);background:var(--card);border-radius:999px;
  padding:5px 12px;font:inherit;font-size:12.5px;font-weight:800;cursor:pointer;color:var(--ink)}
.songchips button.on{background:var(--frog);box-shadow:0 2px 0 var(--ink)}
#mNow{font-size:40px;font-weight:900;letter-spacing:2px;color:var(--ink);line-height:1.15}
.melody-strip{display:flex;gap:6px;overflow-x:auto;padding:8px 2px;margin-top:12px;-webkit-overflow-scrolling:touch}
.mnote{flex:none;min-width:42px;padding:6px 8px;border-radius:10px;border:2px solid var(--ink);background:var(--card);
  text-align:center;font-size:12px;font-weight:800;line-height:1.3;transition:.12s}
.mnote s{display:block;text-decoration:none;font-size:9.5px;color:var(--ink-mute);font-weight:600}
.mnote.cur{background:var(--frog);transform:scale(1.1);box-shadow:0 2px 0 var(--ink)}
.mnote.ok{background:#E9F6E4;color:#2F7D43;border-color:#2F7D43}
.mnote.bad{background:#FBDDDD;color:#D93A3A;border-color:#D93A3A}
.key.hintkey{background:var(--frog-soft);box-shadow:0 4px 0 var(--ink),0 0 0 3px var(--frog-deep);animation:hitpop .9s ease infinite}
/* 线上页（github.io）没有板子的 /api 接口，但 Pages 会发布整个 ESP32/web 目录：
   直接读 boot/sheet_*.webp + boot/audio.opus，播放与板子一致的「捧腹大笑 + 笑声」开机动画。
   只有 boot 资源也加载失败时，才退回静态缩略图蹦跶的兜底动画。 */
.bootfx-lite{position:absolute;inset:0;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:14px;
  background:radial-gradient(circle at 50% 42%,#FFF4C4 0%,#FFE066 38%,#FFD23D 100%);overflow:hidden}
.bootfx-lite .bl-frog{width:min(52vw,210px);height:auto;aspect-ratio:300/480;display:block;filter:drop-shadow(0 10px 0 rgba(44,35,26,.18))}
.bootfx-lite .bl-frog.bl-hop{animation:blHop 0.75s cubic-bezier(.3,1.6,.5,1) infinite}
@keyframes blHop{0%,100%{transform:translateY(0) scale(1,1)}35%{transform:translateY(-26px) scale(.96,1.05)}70%{transform:translateY(0) scale(1.06,.94)}}
.bootfx-lite .bl-title{font-size:25px;font-weight:900;letter-spacing:2px;color:#2C231A}
.bootfx-lite .bl-sub{font-size:12.5px;font-weight:700;color:#6B5A3A;letter-spacing:1px}
.bootfx-lite .bl-hint{font-size:11.5px;font-weight:700;color:#8A744A;letter-spacing:1px;min-height:16px}
.bootfx-lite .bl-note{position:absolute;font-size:26px;font-weight:900;color:#2C231A;opacity:0;animation:blNote 1.8s linear infinite}
.bootfx-lite .bl-note:nth-child(1){left:14%;top:22%;animation-delay:0s}
.bootfx-lite .bl-note:nth-child(2){right:16%;top:30%;animation-delay:.45s}
.bootfx-lite .bl-note:nth-child(3){left:22%;bottom:18%;animation-delay:.9s}
.bootfx-lite .bl-note:nth-child(4){right:20%;bottom:24%;animation-delay:1.35s}
@keyframes blNote{0%{opacity:0;transform:translateY(24px) rotate(-12deg) scale(.8)}25%{opacity:.9}75%{opacity:.8}100%{opacity:0;transform:translateY(-60px) rotate(10deg) scale(1.1)}}
.bootfx-lite .bl-bar{width:120px;height:10px;border:2px solid #2C231A;border-radius:999px;background:#FFFCF2;overflow:hidden;box-shadow:0 3px 0 #2C231A}
.bootfx-lite .bl-bar i{display:block;height:100%;width:0;background:#FFD23D}
.bootfx-lite.hop .bl-bar i{animation:blBar 2.4s ease forwards}
@keyframes blBar{to{width:100%}}
/* 旋律跟弹：本曲设定卡片、节拍点 */
.gmcfg{margin:2px 0 10px;padding:8px 10px;border-radius:12px;border:1.5px dashed var(--ink);background:var(--frog-soft);font-size:12px;font-weight:700;color:var(--ink);line-height:1.55}
.gmcfg b{color:#2F7D43}
.mnote .beats{display:block;font-size:8.5px;color:var(--ink-mute);font-weight:700;letter-spacing:-1px}
</style>
</head>
<body>

<div id="bootFx" class="boot-fx">
  <img id="bootThumb" class="boot-thumb" src="data:image/webp;base64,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" alt="">
  <canvas id="bootCv" class="boot-cv" width="300" height="480"></canvas>
  <div class="boot-bar"><i id="bootBar"></i></div>
  <div class="boot-skip">点按任意处关闭</div>
</div>

<div class="top"><div class="topin">
  <div class="brand">
    <div class="logo"><img class="fv fv-logo" id="frogLogo" data-frog="奶蛙" alt="奶蛙"></div>
    <div>奶蛙 MIDI 键盘<small class="codetxt" id="netChip">192.168.4.1</small></div>
  </div>
  <div class="lamps">
    <button class="lamp" id="btnBle" title="用蓝牙连接板子"><i></i>蓝牙</button>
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
    <img class="frogbig fv" id="frogHero" data-frog="小奶蛙" alt="小奶蛙">
    <div class="froghero-t">
      <b>点一下，就出声。</b>
      <span>奶蛙陪你弹 —— 网页、板子、音箱一起响</span>
    </div>
  </div>

  <div class="card">
    <h2>屏幕<em>OLED 同屏</em></h2>
    <div class="screen">
      <div class="glow"></div>
      <div class="scrrow">
        <div id="scrName">待机</div>
        <div id="scrPage"></div>
      </div>
      <div class="scrline"></div>
      <div id="scrLines" class="scrlines"><div>等 STM32 上报界面…</div></div>
      <div id="scrProgWrap" style="display:none;margin-top:11px">
        <div class="bar"><i id="scrProg"></i></div>
      </div>
      <img class="fv fv-peek" data-frog="奶蛋" alt="">
    </div>
    <div class="hint">上面这几行就是板子 OLED 那一屏：<b>第 1 行永远是当前状态</b>（待机 / 弹奏中 / 音乐中 / 暂停中 / 游戏中），下面 4 行是当前旋钮页的参数（旋钮 1 页：乐器·八度·大调·音量；旋钮 2 页：延音·力度·混响·音效）。放曲子时这里还会出进度条。</div>
  </div>

  <div class="card">
    <h2>琴键<em id="keyInfo">C 大调 · 八度 5</em><img class="fv fv-h2 fv-bounce" data-frog="奶鼠" alt=""></h2>
    <div class="keys" id="keys"></div>
    <div class="hint" id="keyTip"></div>
  </div>

  <div class="card">
    <h2>参数<em>和旋钮双向同步</em><img class="fv fv-h2 fv-pump" data-frog="奶格玛" alt=""></h2>
    <div class="grp">旋钮 1 页 · 音色 · 音域 · 音量</div>
    <div class="row"><label>乐器</label><button class="btn sm" id="bInsGo" style="justify-self:start">去乐器页选 ▸</button><span class="val" id="vIns">1 大钢琴</span></div>
    <div class="row"><label>八度</label><input type="range" id="sOct" min="1" max="7" value="5"><span class="val" id="vOct">5 (C4)</span></div>
    <div class="row"><label>大调</label><input type="range" id="sMaj" min="0" max="11" value="0"><span class="val" id="vMaj">C 大调</span></div>
    <div class="row"><label>音量</label><input type="range" id="sVol" min="0" max="127" value="125"><span class="val" id="vVol">125</span></div>
    <div class="warnbox">音量是芯片级总音量（SCI_VOL），<b>旋钮 1 转到第 4 档也能调</b>，两边改的是同一个值。乐器换成点「去『乐器』页选」：分类 + 搜索，不用再拖 0~127 盲选。</div>

    <div class="grp">旋钮 2 页 · 音效</div>
    <div class="row"><label>延音</label><button class="sw" id="bDam">关闭</button><span class="val" id="vDam">关闭</span></div>
    <div class="row"><label>力度</label><input type="range" id="sExp" min="0" max="127" value="100"><span class="val" id="vExp">100</span></div>
    <div class="row"><label>混响</label><input type="range" id="sRev" min="0" max="15" value="0"><span class="val" id="vRev">关</span></div>
    <div class="row"><label>音效</label><input type="range" id="sEar" min="0" max="3" value="3"><span class="val" id="vEar">强悍</span></div>
    <div class="hint">力度 = 按键触键轻重（NoteOn 音量），越大越响。混响 = VS1053 混响房间大小（0 关，1~15 越大越空）；音效 = EarSpeaker 空间效果（关 / 最少 / 正常 / 强悍）。这两项和旋钮 2 的第 3、4 档是同一个值。</div>
  </div>

</div>

<!-- ============ 曲库 ============ -->
<div class="pane" id="pane-lib">

  <div class="card player">
    <h2>MP3 播放器<em>声音从键盘音箱出</em><img class="fv fv-h2 fv-float" data-frog="奶天使" alt=""></h2>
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
    <h2>MP3 曲库<em id="mp3Info">读取中…</em><img class="fv fv-h2 fv-wag" data-frog="奶狗" alt=""></h2>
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
    <h2>MIDI 曲库<em id="fsInfo">读取中…</em><img class="fv fv-h2 fv-nap" data-frog="奶猫" alt=""></h2>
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
    <span id="lastKey">还没收到按键 —— 试试板载键 / 电脑 1~0 / 触屏琴键</span>
    <img class="fv fv-perk" data-frog="大耳奶兜" alt=""></div>
  </div>

  <div class="card">
    <h2>节奏模仿<em>从 2 拍到越来越长、越来越快</em><img class="fv fv-h2 fv-hop" data-frog="奶跳蛙" alt=""></h2>
    <div class="gamebar">
      <div class="score">
        <div><span>关卡</span><br><b id="rLevel">1</b></div>
        <div><span>连对</span><br><b id="rStreak">0</b></div>
        <div><span>最高关</span><br><b id="rBest">1</b></div>
      </div>
      <div class="seg" id="grDiff">
        <button data-d="easy" class="on">简单</button><button data-d="mid">中等</button><button data-d="hard">困难</button>
      </div>
      <div style="flex:1"></div>
      <button class="btn primary" id="bRhythm">开始</button>
    </div>
    <div class="pitch">
      <div id="rSub">点开始，先听一段节奏，再照敲出来</div>
      <div class="rbeats" id="rBeats"></div>
    </div>
    <div class="hint">喇叭先敲一段节拍，听完照着拍点敲：每拍要落在预定时刻 ±0.5 秒内，按早了或按晚了都算错，空拍不要按。任意键都算一下。</div>
  </div>

  <div class="card">
    <h2>听音猜音<em>从 1 个音到一整串和弦</em><img class="fv fv-h2 fv-peck" data-frog="奶鸡" alt=""></h2>
    <div class="gamebar">
      <div class="score">
        <div><span>关卡</span><br><b id="pLevel">1</b></div>
        <div><span>连对</span><br><b id="pStreak">0</b></div>
        <div><span>最高关</span><br><b id="pBest">1</b></div>
      </div>
      <div class="seg" id="gpDiff">
        <button data-d="easy" class="on">简单</button><button data-d="mid">中等</button><button data-d="hard">困难</button>
      </div>
      <div style="flex:1"></div>
      <button class="btn ghost" id="bReplay">再听一遍</button>
      <button class="btn primary" id="bPitch">开始</button>
    </div>
    <div class="pitch">
      <div id="pTarget">—</div>
      <div id="pSub">点开始，喇叭出音，你按出听到的音</div>
      <div class="tline"><i id="pTime"></i></div>
      <div class="goalbar"><span id="pHintL">1 个音</span><span>限时内按全</span></div>
      <img class="fv fv-look" data-frog="奶豆" alt="">
    </div>
    <div class="pitchref">
      <div class="prhead">按键 ⇄ 音高对照<em>点格子可以先试听</em></div>
      <div class="prgrid" id="pRef"></div>
    </div>
    <div class="hint">喇叭先响几个音（第 1 关 1 个，往后越来越多，到 5 个和弦），听完把听到的音按出来；按错或超时本关重来。下面格子可以点来试听。</div>
  </div>

  <div class="card">
    <h2>旋律跟弹<em>小星星 · 两只老虎 · 生日快乐</em><img class="fv fv-h2 fv-hop" data-frog="奶跳蛙" alt=""></h2>
    <div id="gmCfg" class="gmcfg">选曲后这里会显示本曲需要的 乐器 / 大调 / 八度，并自动帮你切换</div>
    <div class="songchips" id="gmSongs"></div>
    <div class="gamebar">
      <div class="seg" id="gmSpeed"><button data-d="slow" class="on">慢</button><button data-d="mid">中</button><button data-d="fast">快</button></div>
      <div style="flex:1"></div>
      <button class="btn ghost" id="bGmDemo">听示范</button>
      <button class="btn ghost" id="bGmSkip" hidden>跳过示范</button>
      <button class="btn ghost" id="bGmPause" disabled>暂停</button>
      <button class="btn primary" id="bGm">开始</button>
    </div>
    <div class="pitch">
      <div id="mNow">♪</div>
      <div id="mSub">选一首歌，点「听示范」试听，再点「开始」跟着亮起的键弹</div>
    </div>
    <div class="melody-strip" id="mStrip"></div>
    <div class="hint">每首歌按原曲的拍子写：长音会拖长、短音会更快，示范和跟弹都按节奏走（音符格子的宽窄 = 拍数）。选曲会自动把板子切到这首歌需要的乐器、大调、八度；切歌不会自动播放，点「听示范」才试听、点「开始」才跟弹。「听示范」播放中可随时点「暂停 / 继续」；点「开始」后的示范会多出「跳过示范」，点一下直接进入跟弹。开始后 OLED 第 1 行显示「游戏中」。</div>
  </div>

</div>

<!-- ============ 乐器 ============ -->
<div class="pane" id="pane-inst">
  <div class="card">
    <h2>乐器<em>按分类挑，常用的都在第一栏</em><img class="fv fv-h2 fv-shine" data-frog="奶神" alt=""></h2>
    <div class="instcats" id="instCats"></div>
    <div class="searchwrap">
      <input id="instSearch" class="instsearch" type="text" placeholder="搜索乐器：吉他 / 萨克斯 / 钢琴 / 25">
      <img class="fv fv-cheer" data-frog="奶粉" alt="">
    </div>
    <div class="instgrid" id="instGrid"></div>
    <div class="hint" id="instCount"></div>
  </div>
</div>

<!-- ============ 设置 ============ -->
<div class="pane" id="pane-set">

  <div class="card">
    <h2>调试<em>看协议在跑什么</em><img class="fv fv-h2 fv-wobble" data-frog="奶屎" alt=""></h2>
    <div class="btnrow" style="margin:0 0 10px">
      <button class="btn" id="bHello">握手 HELLO</button>
      <button class="btn" id="bStatus">查状态</button>
      <button class="btn ghost" id="bClear">清空日志</button>
    </div>
    <div id="logtxt"></div>
  </div>

  <div class="card">
    <h2>说明<img class="fv fv-h2 fv-right fv-sway" data-frog="奶鱼" alt=""></h2>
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
        <li>OLED 第 1 行常驻<b>当前状态</b>：待机 / 弹奏中（带音名）/ 音乐中 / 暂停中 / 游戏中。网页「屏幕」卡的第一行就是它。</li>
        <li>下面 4 行是当前旋钮页的参数。旋钮 1 页：乐器、八度、大调、音量；旋钮 2 页：延音、力度、混响、音效。</li>
        <li>网页和 OLED 显示的是 STM32 上报的同一份状态（UI_STATE 帧），旋钮切页、改任何一项两边一起变。</li>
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

<!-- 这个浏览器没有 Web Bluetooth 时弹出的引导面板（内容由 bleHelpShow() 填） -->
<div id="bleHelp" role="dialog" aria-modal="true" aria-labelledby="bhTitle">
  <div class="bh-card">
    <h3 id="bhTitle">这个浏览器没有蓝牙接口</h3>
    <div class="bh-who" id="bhWho"></div>
    <div class="bh-tip" id="bhTip"></div>
    <div class="bh-opt hot">
      <b>① 不用换浏览器：走板子热点（任何浏览器都行）</b>
      手机连 WiFi <code>MIDI-Keyboard</code>（密码 <code>midi123456</code>），再打开 <code>http://192.168.4.1</code>。同一个控制台，弹奏、曲库、游戏、上传全都有，只是手机要先切一下 WiFi。
    </div>
    <div class="bh-opt">
      <b>② 想用蓝牙、又不想切 WiFi：换一个带蓝牙的浏览器打开本页</b>
      安卓上 <b>Chrome、Edge、三星浏览器</b> 支持，把本页链接粘过去、点右上角「蓝牙」即可；<b>iPhone 任何浏览器都不支持</b>，只能用 ①。
    </div>
    <div class="bh-btn">
      <button class="ghost" id="bhCopy" type="button">复制本页链接</button>
      <button id="bhOk" type="button">知道了</button>
    </div>
  </div>
</div>

<script>
/* ---------- 开机动画：预抠像奶蛙帧序列画在 canvas 上（透明、干净、无 video 控件），点按任意处关闭 ---------- */
(function(){
  var fx=document.getElementById('bootFx');
  var cv=document.getElementById('bootCv');
  if(!fx||!cv) return;
  var ctx=cv.getContext('2d');
  var FW=300,FH=480,COLS=5,ROWS=4,PER=COLS*ROWS,TOTAL=60,FPS=12,NS=3;
  var sheets=[],gone=false,el=0,last=0,cur=-1,au=null,rafOn=false;
  var bootBar=document.getElementById('bootBar');
  /* 线上页（github.io）没有板子的 /api 接口，但 Pages 会发布整个 ESP32/web 目录：
     线上页直接读 boot/sheet_*.webp + boot/audio.opus，播放和板子一样的捧腹大笑 + 笑声；
     只有连 boot/ 资源也加载失败时，才退回静态缩略图蹦跶的兜底动画。 */
  var LITE=(location.protocol==='https:')||!/^(192\.168\.|10\.|127\.|localhost$)/.test(location.hostname||'');
  var useLite=LITE, drawCtx=ctx, liteBox=null, liteBar=null, liteHint=null;

  function dismiss(){
    if(gone) return; gone=true;
    fx.classList.add('hide');
    if(au){ try{ au.pause(); }catch(e){} }
    setTimeout(function(){ fx.style.display='none'; sheets=[]; },430);
  }

  function hopFallback(){
    if(gone || !liteBox || liteBox.classList.contains('hop')) return;
    liteBox.classList.add('hop');
    if(au){ try{ au.pause(); }catch(e){} au=null; }
    drawCtx=null; liteBar=null; liteHint=null;
    var c=liteBox.querySelector('canvas');
    if(c){
      var th=document.getElementById('bootThumb');
      var img=document.createElement('img');
      img.className='bl-frog bl-hop'; img.alt='奶蛙'; img.src=th?th.src:'';
      c.parentNode.replaceChild(img,c);
    }
    setTimeout(dismiss,2500);
  }

  function runLite(){
    if(gone || liteBox) return;
    sheets=[]; cur=-1; rafOn=false;
    if(au){ try{ au.pause(); }catch(e){} au=null; }
    useLite=true;
    var box=document.createElement('div'); box.className='bootfx-lite';
    box.innerHTML='<span class="bl-note">♪</span><span class="bl-note">♫</span><span class="bl-note">♪</span><span class="bl-note">♬</span>'+
      '<canvas class="bl-frog" width="300" height="480"></canvas>'+
      '<div class="bl-title">奶蛙 MIDI 键盘</div><div class="bl-sub">线上蓝牙版 · 正在准备键盘…</div>'+
      '<div class="bl-bar"><i></i></div><div class="bl-hint">点按任意处关闭</div>';
    fx.appendChild(box); liteBox=box;
    try{ fx.removeChild(cv); }catch(e){}
    var lcv=box.querySelector('canvas');
    drawCtx=lcv?lcv.getContext('2d'):null;
    liteBar=box.querySelector('.bl-bar i');
    liteHint=box.querySelector('.bl-hint');
    try{
      au=new Audio('boot/audio.opus');
      au.preload='auto';
      au.addEventListener('ended',function(){ setTimeout(dismiss,200); });
      au.addEventListener('playing',function(){ if(liteHint) liteHint.textContent='点按任意处关闭'; });
      au.addEventListener('canplay',function(){ if(sheets[0]&&sheets[0].ok){ startAnim(); tryPlay(); } });
      au.addEventListener('error',function(){ if(!rafOn) setTimeout(startAnim,600); });
    }catch(e){}
    load(0);
    setTimeout(dismiss,12000);   /* 兜底：网络慢/资源失败也不卡住页面 */
  }

  function drawOn(c,list,f){
    if(!c) return;
    var s=(f/PER)|0, im=list[s]; if(!im||!im.ok) return;
    var k=f-s*PER;
    c.clearRect(0,0,FW,FH);
    c.drawImage(im.el,(k%COLS)*FW,((k/COLS)|0)*FH,FW,FH,0,0,FW,FH);
  }
  function draw(f){ drawOn(drawCtx,sheets,f); }

  function tryPlay(){
    if(!au) return;
    var p=au.play();
    if(p&&p.catch)p.catch(function(){
      /* 浏览器拦截自动播放：提示用户点一下放行声音 */
      if(liteHint) liteHint.textContent='点一下开启声音 · 再点关闭';
    });
  }

  function startAnim(){
    if(rafOn) return; rafOn=true;
    last=performance.now(); el=0;
    requestAnimationFrame(tick);
  }

  /* 音频作主时钟：帧号跟着 au.currentTime 走，声音和画面不会错位；
     音频还没就绪/被拦截时退回墙上时钟，第一次点按放行后再切回音频时钟。
     下一帧所在的图还没到就停在当前帧等它，不跳帧、不黑屏。 */
  function tick(t){
    if(gone) return;
    var dt=t-last; last=t; if(dt>250) dt=250;
    var f;
    if(au && !au.paused && !au.ended && au.currentTime>0){
      f=Math.floor(au.currentTime*FPS);
    } else {
      el+=dt;
      f=Math.floor(el*FPS/1000);
    }
    if(f>=TOTAL){ dismiss(); return; }
    var bar=liteBar||(!liteBox?bootBar:null);
    if(bar) bar.style.width=Math.min(100,f/TOTAL*100)+'%';
    if(sheets[(f/PER)|0]&&sheets[(f/PER)|0].ok){
      if(f!==cur){ cur=f; draw(f); }
    }
    requestAnimationFrame(tick);
  }

  function load(i){
    if(gone||i>=NS) return;
    var im=new Image(), s={el:im,ok:false};
    sheets[i]=s;
    im.onload=function(){
      if(gone) return;
      s.ok=true;
      if(i===0){
        var th=document.getElementById('bootThumb');
        if(th) th.classList.add('hidden');
        draw(0); cur=0;
        if(!liteBox) cv.classList.add('in');
        if(au && au.readyState>=3){ startAnim(); tryPlay(); }
        else setTimeout(startAnim,800);   /* 音频拉不下来也别卡在首帧 */
      }
      load(i+1);
    };
    im.onerror=function(){
      if(gone) return;
      if(useLite){ hopFallback(); }
      else if(i===0){ runLite(); }
    };
    im.src=useLite?('boot/sheet_'+i+'.webp'):('/api/bootimg?i='+i);
  }

  if(LITE){
    runLite();
  } else {
    /* 音频页面一进来就并行预取，不和首帧图片排队；首帧图到了且音频能播就一起开播 */
    try{
      au=new Audio('/api/bootaudio');
      au.preload='auto';
      au.addEventListener('ended',dismiss);
      au.addEventListener('canplay',function(){ if(sheets[0]&&sheets[0].ok){ startAnim(); tryPlay(); } });
      au.addEventListener('error',function(){ setTimeout(startAnim,800); });
    }catch(e){}
    load(0);
  }

  fx.addEventListener('pointerdown',function(){
    /* 音频被自动播放策略拦下时，第一次点按当作放行手势重试出声；已在播就关闭动画 */
    if(au && au.paused && !au.ended){ tryPlay(); return; }
    dismiss();
  });
  setTimeout(dismiss,12000);   /* 兜底：资源拉取失败/超时也不卡住开机 */
})();

/* =========================================================================
 *  协议（必须与 STM32 的 link.h 一致）
 * ======================================================================= */
const SOF1 = 0xA5, SOF2 = 0x5A, VER = 0x01;
const T = {
  0x01:'MIDI_RAW',0x02:'NOTE',0x03:'PARAM_SET',0x04:'PARAM_RPT',0x05:'STATE',
  0x07:'KEY_NOTE',0x09:'UI_STATE',0x0A:'PLAYER',0x0B:'HELLO',0x0C:'DIAG',
  0x0D:'CH_PROG',0x0E:'PANIC',0x7F:'ACK',0x12:'APP_STATE'
};
const P = {INSTRUMENT:0,OCTAVE:1,MAJOR:2,DAMPER:3,MODULATION:4,REVERB:5,CHORUS:6,EXPRESSION:7,VOLUME:8,EARSPEAKER:9};
const EAR_NAMES=['关','最少','正常','强悍'];
const APP_NAMES=['待机','弹奏中','音乐中','暂停中','游戏中'];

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

let pIns=0,pOct=5,pMaj=0,pVol=125,pDam=0,pExp=100,pRev=0,pCho=0,pMod=0,pEar=3;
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
/* 应用场景 / 游戏关卡 / 当前按住的音：来自 UI_STATE 第 5~7 字节（老固件只有 4 字节时全按默认值） */
let curApp=0, curLvl=0, curNote=255;
const CURSOR_NAME={1:['乐器','八度','大调','音量'],2:['延音','力度','混响','音效']};
const SCR={0:{n:'待机',h:'等 STM32 上报界面…'},8:{n:'弹奏中',h:'按琴键、按板上键盘都能弹'}};

function onFrame(type,pl){
  lastRxTs=Date.now(); setDot('dStm',true);
  let desc='';
  switch(type){
    case 0x04:
      pIns=pl[0];pOct=pl[1];pMaj=pl[2];pDam=pl[3];
      pMod=pl[4];pRev=pl[5]&15;pCho=pl[6];pExp=pl[7];pVol=pl[8];
      pEar=pl.length>=10?pl[9]:3;
      syncParams();
      desc='音量='+pVol+' 八度='+pOct+' 大调='+MAJOR_NAMES[pMaj]+' 乐器='+(INST_NAMES[pIns]||pIns);
      break;
    case 0x05: desc='模式='+(pl[0]===0x21?'仅弹奏':'0x'+pl[0].toString(16)); break;
    case 0x07: emitKey(pl[0],pl[2]?1:0); return;   /* 物理按键：不进日志，直接喂游戏 */
    case 0x09: updateUiState(pl); desc='界面='+APP_NAMES[curApp]+(curApp===4&&curLvl?' '+curLvl:''); break;
    case 0x0A: desc='播放 '+(['停止','播放中','暂停'][pl[0]])+' '+pl[1]+'%'; break;
    case 0x0C: desc='OLED '+(pl[0]?'在线':'离线'); break;
    case 0x7F: desc='应答 '+(T[pl[0]]||pl[0])+' → '+(pl[1]===0?'成功':'失败'); break;
    default: desc='';
  }
  log('rx',(T[type]||('0x'+type.toString(16)))+(desc?'  '+desc:''));
}

/* 顶部状态行文字：和板子 OLED 第 1 行一字不差（两边都从 Link_AppState 来） */
function statusText(){
  if(curApp===4) return '游戏中';
  if(curApp===1) return curNote!==255 ? ('弹奏中 '+noteName(curNote)) : '弹奏中';
  return APP_NAMES[curApp]||'待机';
}
/* 下面 4 行参数：和 MODE.c 的 OLED_Page1/Page2 逐行对应 */
function oledLines(){
  if(curPage===2){
    return ['延音踏板:'+(pDam?'开':'关'),
            '力度:'+pExp,
            '混响:'+(pRev?pRev:'关'),
            '音效:'+EAR_NAMES[pEar&3]];
  }
  return ['乐器:'+(INST_NAMES[pIns]||pIns),
          '八度:'+pOct+'('+OCT_NAMES[pOct]+')',
          '大调:'+MAJOR_NAMES[pMaj]+'大调',
          '音量:'+pVol];
}

function updateUiState(pl){
  curScreen=pl[0]||0; curPage=pl[1]||1; curCursor=pl[2]||0; curFlags=pl[3]||0;
  curApp=(pl.length>=5)?pl[4]:0;
  curLvl=pl[5]||0;
  curNote=(pl.length>=7)?pl[6]:255;
  document.getElementById('scrName').textContent=statusText();
  const names=CURSOR_NAME[curPage]||[];
  const cn=names[curCursor]||'';
  document.getElementById('scrPage').textContent='P'+curPage+(cn?' · '+cn:'');
  const box=document.getElementById('scrLines');
  if(box){
    box.innerHTML=oledLines().map(function(t,i){
      return '<div'+(i===curCursor?' class="cur"':'')+'>'+(i===curCursor?'▸ ':'&nbsp;&nbsp;')+t+'</div>';
    }).join('');
  }

  const playing=!!(curFlags&1), paused=!!(curFlags&2);
  const w=document.getElementById('scrProgWrap');
  if(curApp===2||curApp===3||playing||paused){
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
  ['sOct','vOct',()=>pOct,v=>v+' ('+OCT_NAMES[v]+')'],
  ['sMaj','vMaj',()=>pMaj,v=>MAJOR_NAMES[v]+' 大调'],
  ['sExp','vExp',()=>pExp,v=>v],
  ['sVol','vVol',()=>pVol,v=>v],
  ['sRev','vRev',()=>pRev,v=>v?String(v):'关'],
  ['sEar','vEar',()=>pEar,v=>EAR_NAMES[v&3]]
];
function syncParams(){
  uiMap.forEach(function(m){
    const el=document.getElementById(m[0]), lb=document.getElementById(m[1]);
    const v=m[2]();
    if(el&&document.activeElement!==el) el.value=v;
    if(lb) lb.textContent=m[3](v);
  });
  const vins=document.getElementById('vIns'); if(vins) vins.textContent=INST_NAMES[pIns]||pIns;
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
function setDot(id,ok){ const el=document.getElementById(id); if(!el) return; el.classList.toggle('on',ok===true); el.classList.toggle('err',ok===false); el.classList.toggle('wait',ok===null); }
/* 「蓝牙」按钮本身就是一盏灯：连上=绿，断开/连不上=红，搜索中=橙，主动关掉=灰。
   除了切 class，圆点颜色直接写内联样式兜底 —— 有些手机浏览器对 button 里的
   class 样式反应慢/被覆盖，之前就出现过"明明连上了灯还是灰的"。 */
let bleLampState=undefined;
function bleLamp(ok){
  bleLampState=ok;
  setDot('btnBle', ok);
  const el=document.getElementById('btnBle'); if(!el) return;
  const dot=el.querySelector('i');
  const col = ok===true?'#83CC73':(ok===false?'#FF4D4D':(ok===null?'#E8A33D':'#D9CFBA'));
  if(dot){ dot.style.background=col; dot.style.boxShadow = ok===true?'0 0 0 2px rgba(131,204,115,.4)':(ok===false?'0 0 0 2px rgba(255,77,77,.3)':(ok===null?'0 0 0 2px rgba(232,163,61,.32)':'none')); }
  el.style.background = ok===true?'#E6F7DF':'';
  el.style.color = ok===true?'#2C231A':'';
}
/* 每 0.5s 对着真实链路状态校准一次，保证灯永远跟"是否连着"一致 */
function bleLampSync(){
  /* 有的安卓机蓝牙已经悄悄断了但 gattserverdisconnected 事件不触发，
     这里主动读一次 gatt.connected，发现断了立刻走自动重连，避免发送队列卡死 */
  if(Net.kind==='ble' && Net.ready && Net.dev && Net.dev.gatt && Net.dev.gatt.connected===false){
    Net.ready=false; setDot('dWs',false); setDot('dStm',null);
    if(bleWant){ bleLamp(false); bleRetryN=0; bleScheduleRetry(); }
  }
  if(Net.kind==='ble' && Net.ready){ if(bleLampState!==true) bleLamp(true); }
  else if(Net.kind==='ble' && !Net.ready){ if(bleLampState!==false) bleLamp(false); }
  else if(bleLampState===true){ bleLamp(bleWant?false:undefined); }
}

/* =========================================================================
 *  传输层：WebSocket（板子热点） / Web Bluetooth（BLE）
 *
 *  上层只认三个口子，换传输方式不用动任何业务代码：
 *    Net.ready   是否已连上
 *    Net.send(u8) 发一帧，内部自己分片
 *    Net.kind    'ws' | 'ble' | 'none'
 *
 *  两种传输都是「字节流」：帧仍是原来那套 A5 5A 帧，收到的字节逐个喂给
 *  feed()，所以 BLE 的 MTU 分片对解析层完全透明 —— 不需要再加一层解包协议。
 *
 *  什么时候用哪个：
 *    · 页面由板子自己提供（http://192.168.4.1）→ 自动连 WebSocket，和以前一样
 *    · 页面挂在公网（https://…，GitHub Pages）→ 不再自动连，等用户点「蓝牙」
 *      按钮（https 页面里连 ws:// 会被浏览器按混合内容拦掉，这是硬规矩）
 * ======================================================================= */
const BLE_SVC='6e400001-b5a3-f393-e0a9-e50e24dcca9e';   /* Nordic UART Service */
const BLE_RX ='6e400002-b5a3-f393-e0a9-e50e24dcca9e';   /* 写：网页 → 板子 */
const BLE_TX ='6e400003-b5a3-f393-e0a9-e50e24dcca9e';   /* 通知：板子 → 网页 */

const Net={
  kind:'none', ready:false,
  ws:null, wsOn:false,                    /* wsOn：允许 WebSocket 自动重连 */
  dev:null, chRx:null, chTx:null,         /* BLE：设备 / 写特征 / 通知特征 */
  mtu:244, q:[], busy:false,
  retry:0
};

/* ---------------- WebSocket ---------------- */
function wsConnect(){
  if(!Net.wsOn) return;
  const host=location.hostname||'192.168.4.1';
  const ws=new WebSocket('ws://'+host+':81/');
  Net.ws=ws; ws.binaryType='arraybuffer';
  ws.onopen=function(){
    Net.kind='ws'; Net.ready=true; Net.retry=0; lastRxTs=Date.now();
    setDot('dWs',true); setDot('dStm',null);
    log('tx','WebSocket 已连接 → '+host+':81'); sendHello();
  };
  ws.onclose=function(){
    Net.ready=false; setDot('dWs',false); setDot('dStm',null);
    if(!Net.wsOn) return;
    Net.retry=Math.min(Net.retry+1,6); const w=400*Net.retry;
    log('er','WebSocket 断开，'+w+'ms 后重连'); setTimeout(wsConnect,w);
  };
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
/* 保留旧名字：页面各处和启动流程都还在调 connect() */
function connect(){ Net.wsOn=true; wsConnect(); }
function wsStop(){ Net.wsOn=false; if(Net.ws){ try{Net.ws.close();}catch(e){} Net.ws=null; } }

/* ---------------- Web Bluetooth ---------------- */
function bleSupported(){ return !!(navigator.bluetooth); }

/* 这个浏览器没有 Web Bluetooth（大多是 App 内置浏览器、国产手机自带浏览器、
   iOS 上的任何浏览器）。这个接口是浏览器自带的，网页补不出来，所以这里
   不做“点了没反应”，而是把两条可行路线摆出来：热点页（通用）或换 Chrome/Edge。 */
function bleHelpShow(){
  const ua=navigator.userAgent||'';
  const inApp=/Doubao|MicroMessenger|QQ\/|Weibo|Alipay|baiduboxapp|aweme|NewsArticle|Kwai|Bytedance/i.test(ua);
  let who='当前浏览器';
  if(/Doubao/i.test(ua)) who='豆包内置浏览器';
  else if(/MicroMessenger/i.test(ua)) who='微信内置浏览器';
  else if(/QQ\//i.test(ua)) who='QQ 内置浏览器';
  else if(/baiduboxapp/i.test(ua)) who='百度 App 内置浏览器';
  else if(/Weibo/i.test(ua)) who='微博内置浏览器';
  else if(/HuaweiBrowser/i.test(ua)) who='华为浏览器';
  else if(/MiuiBrowser|XiaoMi/i.test(ua)) who='小米浏览器';
  else if(/HeyTapBrowser/i.test(ua)) who='OPPO 浏览器';
  else if(/vivoBrowser|Vivo/i.test(ua)) who='vivo 浏览器';
  else if(/MQQBrowser/i.test(ua)) who='QQ 浏览器（X5 内核）';
  else if(/UCBrowser/i.test(ua)) who='UC 浏览器（多为 X5 内核）';
  else if(/Quark/i.test(ua)) who='夸克浏览器';
  else if(/TBS\//i.test(ua)) who='X5 内核浏览器';
  else if(/Firefox/i.test(ua)) who='Firefox';
  else if(/CriOS|FxiOS/i.test(ua)) who='iOS 上的 Chrome / Firefox（底层受限）';
  else if(/iPhone|iPad|iPod/i.test(ua)) who='iPhone / iPad 上的浏览器';
  else if(/Safari/i.test(ua) && !/Chrome|Chromium|Edg/i.test(ua)) who='Safari';
  if(/wv\)/i.test(ua) && who==='当前浏览器') who='App 内嵌网页（WebView）';
  const w=document.getElementById('bhWho');
  if(w) w.textContent=who+' 不支持 Web Bluetooth（这个接口是浏览器内核自带的，网页这边补不出来），所以在这个浏览器里连不上蓝牙。';
  const t=document.getElementById('bhTip');
  if(t){
    if(inApp){ t.textContent='你是从 App 里点进来的：点右上角「⋯ / 分享」→「在浏览器中打开」，用手机自带的浏览器再试（能不能行取决于自带浏览器是否支持，不行就走 ①）。'; t.classList.add('show'); }
    else if(/iPhone|iPad|iPod|CriOS|FxiOS/i.test(ua)){ t.textContent='iPhone 上所有浏览器都不支持 Web Bluetooth，请直接用方案 ①。'; t.classList.add('show'); }
    else { t.classList.remove('show'); }
  }
  const box=document.getElementById('bleHelp');
  if(box) box.classList.add('show');
  log('er','当前浏览器不支持 Web Bluetooth（'+who+'），已弹出替代方案提示');
}

/* bleWant：用户希望保持着蓝牙连接。
   点「蓝牙」连上 → true（掉线后自动重连）；再点「蓝牙」主动断开 → false（不再自动连）。 */
let bleWant=false, bleRetryT=null, bleRetryN=0;

function bleClick(){
  if(!bleSupported()){ bleLamp(false); bleHelpShow(); return; }
  if(Net.kind==='ble' && Net.ready){                       /* 已连：点一下断开 */
    bleWant=false;
    if(bleRetryT){ clearTimeout(bleRetryT); bleRetryT=null; }
    if(Net.dev){ try{Net.dev.gatt.disconnect();}catch(e){} }
    bleLost(); bleLamp(undefined); log('sy','已断开蓝牙');
    return;
  }
  /* 之前连过、只是掉线了：直接拿同一个设备句柄重连，不用再走一遍设备弹窗 */
  if(Net.kind==='ble' && Net.dev){
    bleWant=true; bleRetryN=0; bleLamp(null);
    if(bleRetryT){ clearTimeout(bleRetryT); bleRetryT=null; }
    log('sy','正在重连蓝牙设备…');
    bleAttach(Net.dev).catch(function(e){
      log('er','重连失败，重新选择设备：'+(e&&e.message?e.message:e));
      Net.dev=null; Net.kind='none'; bleLamp(false); bleConnect();
    });
    return;
  }
  bleConnect();
}

async function bleConnect(){
  if(!bleSupported()){ bleLamp(false); bleHelpShow(); return; }
  bleLamp(null);                                 /* 橙灯：正在搜索 / 连接中 */
  try{
    log('sy','正在搜索蓝牙设备，请在弹窗里选 MIDI-Keyboard…');
    const dev=await navigator.bluetooth.requestDevice({
      filters:[{namePrefix:'MIDI'}],
      optionalServices:[BLE_SVC]
    });
    wsStop();                                   /* 蓝牙优先，把 WiFi 那条关掉 */
    await bleAttach(dev);
  }catch(e){
    const msg=(e&&e.message)?e.message:String(e);
    bleLamp(false);                              /* 红灯：没连上 */
    /* 有些浏览器/内核（X5 内核的 UC、夸克、QQ 浏览器，App 内嵌 WebView 等）
       挂着 navigator.bluetooth 这个壳，但 requestDevice 一调就抛
       “Web Bluetooth is not supported on this platform.” —— 等于没有。
       这种情况不要只打一行红字，直接把替代方案面板弹出来。 */
    if(/not supported on this platform|not supported|not available/i.test(msg)){ bleHelpShow(); return; }
    log('er','蓝牙连接取消或失败：'+msg);
  }
}

async function bleAttach(dev){
  Net.dev=dev;
  dev.removeEventListener('gattserverdisconnected',bleLost);
  dev.addEventListener('gattserverdisconnected',bleLost);

  const server=await dev.gatt.connect();
  const svc=await server.getPrimaryService(BLE_SVC);
  Net.chRx=await svc.getCharacteristic(BLE_RX);
  Net.chTx=await svc.getCharacteristic(BLE_TX);

  Net.chTx.removeEventListener('characteristicvaluechanged',bleRx);
  Net.chTx.addEventListener('characteristicvaluechanged',bleRx);
  await Net.chTx.startNotifications();

  Net.kind='ble'; Net.ready=true; Net.retry=0; Net.mtu=244; Net.q.length=0;
  bleWant=true; bleRetryN=0;
  lastRxTs=Date.now();
  setDot('dWs',true); setDot('dStm',null);
  bleLamp(true);                               /* 绿灯：蓝牙已连上 */
  const chip=document.getElementById('netChip'); if(chip) chip.textContent='BLE · v1220i';
  log('tx','蓝牙已连接 → '+(dev.name||dev.id));
  bleRun(); sendHello();
}

function bleRx(ev){
  const dv=ev.target.value;
  feed(new Uint8Array(dv.buffer,dv.byteOffset,dv.byteLength));
}

/* 掉线后自动重连：手机息屏、切后台、走远、系统省电杀连接都会让链路断掉，
   以前这时候只能人工再点「蓝牙」。Web Bluetooth 允许在授权过的设备上
   直接 dev.gatt.connect() 重连（不需要再弹窗），所以这里退避重试。 */
function bleScheduleRetry(){
  if(!bleWant || Net.ready || bleRetryT) return;
  bleRetryN++;
  if(bleRetryN>25){ bleLamp(false); log('er','蓝牙自动重连 25 次都没成功，点一下右上角「蓝牙」手动重连'); return; }
  const wait=Math.min(500*bleRetryN, 4000);
  bleRetryT=setTimeout(function(){
    bleRetryT=null;
    if(!bleWant || Net.ready) return;
    if(!Net.dev || !Net.dev.gatt){ bleRetryN=99; return; }
    bleAttach(Net.dev).then(function(){
      log('sy','蓝牙已自动重连');
    }).catch(function(e){
      if(!Net.ready){ log('er','自动重连没成功（第 '+bleRetryN+' 次）：'+(e&&e.message?e.message:e)); }
      bleScheduleRetry();
    });
  }, wait);
}

function bleLost(){
  Net.ready=false; setDot('dWs',false); setDot('dStm',null);
  const chip=document.getElementById('netChip'); if(chip) chip.textContent='未连接 · v1220i';
  if(!bleWant){ log('sy','蓝牙已断开'); return; }
  bleLamp(false);                              /* 红灯：断开了，正在自动重连 */
  log('er','蓝牙断开（息屏、切后台、离板子太远都会断），正在自动重连…');
  bleRetryN=0;
  bleScheduleRetry();
}

/* 从后台切回来 / 解锁亮屏：如果本来应该连着、现在断了，立刻补一次重连（不等退避） */
document.addEventListener('visibilitychange',function(){
  if(document.visibilityState!=='visible') return;
  if(bleWant && !Net.ready && Net.kind==='ble' && Net.dev){
    bleRetryN=0; if(bleRetryT){ clearTimeout(bleRetryT); bleRetryT=null; }
    bleScheduleRetry();
  }
});
window.addEventListener('focus',function(){
  if(bleWant && !Net.ready && Net.kind==='ble' && Net.dev && !bleRetryT){ bleRetryN=0; bleScheduleRetry(); }
});

/* 一帧拆成 MTU-3 的小包发出去；包太长就先降到 20 字节再重发这一段 */
function bleSend(bytes){
  Net.q.push(bytes);
  while(Net.q.length>64) Net.q.shift();        /* 堆太多说明链路堵了，丢最老的 */
  bleRun();
  return true;
}

async function bleRun(){
  if(Net.busy || !Net.chRx) return;
  Net.busy=true;
  try{
    while(Net.q.length && Net.ready){
      const b=Net.q.shift();
      let off=0;
      while(off<b.length){
        const n=Math.min(Net.mtu, b.length-off);
        const cs=b.subarray(off, off+n);
        try{
          /* 单次写入加超时：安卓 BLE 偶尔 writeValue 返回的 Promise 永远不 resolve，
             会把 Net.busy 永久卡在 true，之后所有提示音/按键帧全堵死在队列里。
             超时就判链路失效，断开走自动重连。 */
          const wr = (Net.chRx.writeValueWithoutResponse ? Net.chRx.writeValueWithoutResponse(cs) : Net.chRx.writeValue(cs));
          const to = new Promise(function(_,rej){ setTimeout(function(){ rej(new Error('蓝牙写入超时')); }, 1200); });
          await Promise.race([wr, to]);
          off+=n;
        }catch(e){
          if(Net.mtu>20 && !(e && /超时/.test(e.message||''))){ Net.mtu=20; log('sy','蓝牙单包太长，降到 20 字节重发'); continue; }
          throw e;
        }
      }
    }
  }catch(e){
    log('er','蓝牙发送失败：'+(e&&e.message?e.message:e));
    if(Net.kind==='ble'){
      Net.ready=false; Net.q.length=0; setDot('dWs',false); setDot('dStm',null); bleLamp(false);
      try{ if(Net.dev && Net.dev.gatt) Net.dev.gatt.disconnect(); }catch(_){}
      if(bleWant){ bleRetryN=0; bleScheduleRetry(); }
    }
  }
  Net.busy=false;
}

/* ---------------- 统一出口 ---------------- */
function send(bytes){
  if(!Net.ready){ log('er','还没连上，发送被丢弃'); return false; }
  if(Net.kind==='ble') return bleSend(bytes);
  try{ Net.ws.send(bytes); return true; }catch(e){ log('er','发送失败：'+e); return false; }
}
function sendHello(){ if(send(build(0x0B,[]))) log('tx','HELLO'); }
function sendParam(id,v){ if(send(build(0x03,[id,v]))) log('tx','PARAM_SET #'+id+'='+v); }
function sendKeyNote(idx,vel,on){ send(build(0x07,[idx,vel,on?1:0])); }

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
/* 曲库相关的所有接口（列表 / 播放 / 暂停 / 进度 / 拖动 / 上传 / 删除 / 试听）
   都是板子 ESP32 上的 HTTP 接口 /api/...，只有页面由板子自己提供（热点页
   http://192.168.4.1）时才存在。线上页（GitHub Pages）里蓝牙通道只转发演奏帧、
   这些 /api 在 github.io 上根本不存在（404），所以线上模式统一拦下来并明确提示，
   不再让界面卡在“读取中…”。 */
function libBlocked(act){
  if(typeof ON_LOCAL!=='undefined' && ON_LOCAL) return false;
  log('er','曲库'+(act||'')+'只能在热点页使用：连 WiFi「MIDI-Keyboard」（密码 midi123456）后打开 http://192.168.4.1');
  return true;
}
let songList=[],curSong='',plState=0,plTotMs=0,plPosMs=0;
function fmtMs(ms){ if(!ms||ms<0) return '--:--'; const s=Math.floor(ms/1000); return Math.floor(s/60)+':'+String(s%60).padStart(2,'0'); }
function fmtSec(s){ if(!s||s<0) return '--:--'; s=Math.floor(s); return Math.floor(s/60)+':'+String(s%60).padStart(2,'0'); }
function fmtSize(n){ if(!n) return '0 B'; if(n<1024) return n+' B'; if(n<1048576) return (n/1024).toFixed(1)+' K'; return (n/1048576).toFixed(1)+' M'; }
function post(url){ return fetch(url,{method:'POST'}).then(r=>r.json()); }

function loadSongs(){
  if(libBlocked('列表')){ const el=document.getElementById('fsInfo'); if(el) el.textContent='仅热点可用'; return; }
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
  if(libBlocked('播放')) return;
  log('tx','播放 MIDI《'+name+'》…');
  post('/api/play?n='+encodeURIComponent(name)).then(function(j){
    if(!j.ok){ log('er','播放失败：'+(j.e||'未知')); return; }
    curSong=j.n; plTotMs=j.ms; plPosMs=0; plState=1;
    log('rx','开始播放，'+j.evt+' 事件 / '+fmtMs(j.ms));
    refreshNp(); loadSongs();
  }).catch(function(e){ log('er','播放请求失败：'+e); });
}
function songCtl(a){ if(libBlocked('控制')) return; post('/api/ctl?a='+a).then(function(){ if(a==='stop'){ plState=0;plPosMs=0;refreshNp(); } }); }
function togglePause(){ if(plState===1) songCtl('pause'); else if(plState===2) songCtl('resume'); }

/* =========================================================================
 *  MP3：播放器 + 进度条拖动
 * ======================================================================= */
let mp3Timer=null, mp3Dur=0, mp3Pos=0, mp3Br=0, mp3Playing=false, mp3Paused=false;
/* 曲库正在放歌（播放或暂停）时，VS1053 处于 MP3 解码模式，不能叠 MIDI 提示音/参数，
   否则要么出杂音要么把正在放的歌打断。游戏里的「听示范」遇到这种情况自动静音。 */
function mp3Busy(){ return !!(mp3Playing || mp3Paused); }
let seeking=false, seekHold=0;

function loadMp3(){
  if(libBlocked('列表')){ const el=document.getElementById('mp3Info'); if(el) el.textContent='仅热点可用'; return; }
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
  if(!ON_LOCAL) return;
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
    var pl=document.querySelector('#pane-lib .player');
    if(pl) pl.classList.toggle('playing', mp3Playing && !mp3Paused);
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
  if(libBlocked('拖动进度')) return;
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
  if(libBlocked('播放')) return;
  lastMp3=name;
  log('tx','MP3 → 键盘音箱：《'+name+'》');
  post('/api/mp3play?n='+encodeURIComponent(name)).then(function(j){
    if(j&&j.ok===0){ log('er','这个文件不是 MP3（可能是 AAC 改名），VS1053 放不了'); return; }
    setTimeout(pollMp3,400);
  }).catch(function(e){ log('er','请求失败：'+e); });
}
function stopMp3(){ if(libBlocked('控制')) return; post('/api/mp3ctl?a=stop').then(function(){ seeking=false; pollMp3(); }); }

/* 暂停：文件不关、位置不动，只停供码流；继续从原处接着放 */
function pauseMp3(){ if(libBlocked('控制')) return; post('/api/mp3ctl?a=pause').then(function(){ setTimeout(pollMp3,200); }); }
function resumeMp3(){ if(libBlocked('控制')) return; post('/api/mp3ctl?a=resume').then(function(){ setTimeout(pollMp3,200); }); }
function togglePause(){ mp3Paused ? resumeMp3() : pauseMp3(); }

/* 从头播放：再放一遍这首 */
function toggleMp3(){
  if(!lastMp3){ log('er','先点列表里的曲名开始播放'); return; }
  playMp3(lastMp3);
}
function delMp3(name){ if(libBlocked('删除')) return; if(!confirm('删掉《'+name+'》？')) return; post('/api/mp3del?n='+encodeURIComponent(name)).then(loadMp3); }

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
  if(libBlocked('试听')) return;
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
  if(libBlocked('上传')) return;
  if(!files.length) return;
  /* 立刻拍成普通数组：change 回调紧接着会 this.value='' 清空 input，
     它的 FileList 是活的，等 fetch 回来再看 files 就已经是空的了（上传会静默没反应） */
  const arr=[];
  for(let k=0;k<files.length;k++) arr.push(files[k]);
  let i=0;
  const ui={ bar:document.getElementById('mp3UpBar'),
             fill:document.getElementById('mp3UpFill'),
             txt:document.getElementById('mp3UpTxt'),
             em:document.getElementById('mp3Info') };
  ui.bar.style.display='flex';
  /* 竖屏时卡片可能在屏幕外，先滚过去，保证进度条真的能被看到 */
  setTimeout(function(){ try{ ui.bar.scrollIntoView({block:'center',behavior:'smooth'}); }catch(_){} },60);
  const next=function(){
    if(i>=arr.length){ ui.bar.style.display='none'; loadMp3(); return; }
    const f=arr[i++];
    ui.fill.classList.remove('indet'); ui.fill.style.width='0%';
    ui.txt.textContent='上传 '+i+'/'+arr.length+' · 0%';
    uploadOne('/api/mp3up',f,ui,i,arr.length,function(ok,t){
      if(t==='__abort__'){ ui.bar.style.display='none'; loadMp3(); return; }
      /* 板子失败时会给 {"ok":0,"err":"nospace|io|open"}，照实说原因；
         连响应都没有（t 为空）就是连接断了——多半是传太久手机锁屏/切后台了 */
      let err='',j=null; try{ j=JSON.parse(t); }catch(_){}
      if(j&&!j.ok) err = j.err==='nospace' ? '空间不够，装不下' : (j.err==='open' ? '打不开文件' : (j.err==='io' ? '写盘出错' : '上传失败'));
      if(ok && j && j.ok) log('rx','已存 '+f.name+'（'+fmtSize(j.sz||f.size)+'）');
      else log('er','失败 '+f.name+(err?'：'+err:'：连接断了（传的时候别锁屏、别切后台）'));
      next();
    });
  };
  /* 先问板子还剩多少：一次要传的总大小超过可用容量就别白传了 */
  fetch('/api/mp3list').then(r=>r.json()).then(function(j){
    if(j&&j.ok&&j.free!=null){
      let need=0; for(let k=0;k<arr.length;k++) need+=(arr[k].size||0);
      if(need>j.free){ ui.bar.style.display='none'; log('er','存不下：要传 '+fmtSize(need)+'，板子只剩 '+fmtSize(j.free)+'（要留 512K 余量）'); return; }
    }
    next();
  }).catch(next);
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
 *  游戏：节奏模仿 —— 先听后敲；2 拍起步，逐关加长、加快、加空拍
 * ======================================================================= */
const GR={ run:false, level:1, best:1, streak:0, bpm:72, beatDur:833, tol:500,
           beats:[], cur:0, phase:'idle', waitTap:false, waitRest:false,
           beatTimer:0, timers:[], rhKey:7, diff:'easy',
           userStart:0, sched:0 };
/* 三档难度：最多拍数、速度区间、空拍概率（简单最慢最少拍、无空拍） */
const GR_DIFF={
  easy:{max:3, bpmLo:55, bpmHi:75,  rest:0.0},
  mid: {max:6, bpmLo:66, bpmHi:110, rest:0.15},
  hard:{max:10,bpmLo:80, bpmHi:150, rest:0.35}
};

/* 游戏自动提示音统一走这里：只在开始时发一次 NoteOn，到时发 NoteOff。
   之前为了防蓝牙丢帧在 150ms 后补发 NoteOn，正常连接时会变成“连续响两下”，
   听感像两个极短的音，节奏模仿/听音猜音都会误解，因此去掉补发。 */
function clueTone(idx, holdMs){
  if(!Net.ready){ log('er','提示音没发出去：板子还没连上'); return; }
  sendKeyNote(idx,100,1);
  setTimeout(function(){ if(Net.ready) sendKeyNote(idx,0,0); }, Math.max(200, holdMs));
}

function grStart(){
  if(GR.run){ grStop(); return; }
  GR.run=true; GR.level=1; GR.best=1; GR.streak=0;
  if(Net.ready && !mp3Busy()) gmEnsureMidi();   /* 防止芯片停在 MP3 模式导致提示音全哑 */
  document.getElementById('bRhythm').textContent='结束';
  document.getElementById('rLevel').textContent='1';
  document.getElementById('rStreak').textContent='0';
  document.getElementById('rBest').textContent='1';
  document.getElementById('rSub').textContent='准备…';
  setTimeout(function(){ if(GR.run) grNext(); }, 1200);
  log('sy','节奏模仿开始'); appSync();
}
function grStop(){
  GR.run=false; GR.phase='idle'; GR.waitTap=GR.waitRest=false;
  clearTimeout(GR.beatTimer); GR.timers.forEach(clearTimeout); GR.timers=[];
  document.getElementById('bRhythm').textContent='开始';
  document.getElementById('rSub').textContent='已结束，点「开始」重来';
  grDraw([]); appSync();
}
function grNext(){
  if(!GR.run) return;
  const cfg=GR_DIFF[GR.diff];
  const n=Math.min(GR.level+1,cfg.max);              /* 第1关2拍，按档封顶 */
  const step=Math.round((cfg.bpmHi-cfg.bpmLo)/(cfg.max-1));
  GR.bpm=Math.min(cfg.bpmLo+(GR.level-1)*step,cfg.bpmHi);
  GR.beatDur=60000/GR.bpm;
  /* 严格节拍：容限 ±0.5s 封顶；拍快时按拍长 45% 收窄，避免相邻拍窗口叠在一起 */
  GR.tol=Math.min(500, GR.beatDur*0.45);
  const restP=cfg.rest;
  let beats=null, tries=0;
  while(!beats && tries++<40){
    const b=[];
    for(let i=0;i<n;i++){
      const hit=(i===0||i===n-1)?1:(Math.random()>=restP?1:0);
      b.push(hit);
    }
    if(b.reduce(function(a,x){return a+x;},0)>=2) beats=b;
  }
  GR.beats=beats||[1,1];
  GR.cur=0;
  const pool=playables(), m=Math.floor(pool.length/2);
  GR.rhKey=pool[m]!==undefined?pool[m]:7;
  document.getElementById('rLevel').textContent=GR.level;
  document.getElementById('rSub').textContent='听节奏…（'+GR.bpm+' BPM，'+GR.beats.length+' 拍）';
  grDraw(GR.beats);
  appSync();
  grPlay();
}
function grPlay(){
  GR.phase='listen';
  GR.timers=[];
  GR.beats.forEach(function(b,i){
    const t=setTimeout(function(){
      grHighlight(i);
      if(b===1){
        clueTone(GR.rhKey, Math.max(220, GR.beatDur*0.62));
        log('tx','节奏提示音 '+noteName(noteOf(GR.rhKey)));
      }
    }, i*GR.beatDur);
    GR.timers.push(t);
  });
  GR.timers.push(setTimeout(function(){ if(GR.run){ GR.cur=0; grUserBeat(); } },
    GR.beats.length*GR.beatDur+850));   /* 听完留 0.85s 空白，和“开始敲”明显分开 */
}
function grUserBeat(){
  if(!GR.run) return;
  if(GR.cur>=GR.beats.length){ grWin(); return; }
  GR.phase='user';
  if(GR.cur===0) GR.userStart=performance.now()+300;  /* 绝对节拍时间轴：留 300ms 预备，第一拍落在 userStart */
  const i=GR.cur, now=performance.now();
  const sched=GR.userStart+i*GR.beatDur;
  GR.sched=sched;
  grHighlight(i);
  if(GR.beats[i]===1){
    GR.waitTap=true;
    const late=Math.max(60, sched+GR.tol-now);
    GR.beatTimer=setTimeout(function(){ if(GR.waitTap){ GR.waitTap=false; grFail(i,'这一拍按晚了'); } }, late);
  }else{
    GR.waitRest=true;
    /* 空拍窗口内敲算错；窗口过后进入下一拍 */
    GR.beatTimer=setTimeout(function(){ GR.waitRest=false; grAdvance(); }, Math.max(60, sched+GR.tol-now));
  }
}
function grAdvance(){ GR.cur++; grUserBeat(); }
function grTap(){
  if(!GR.run||GR.phase!=='user') return;
  const now=performance.now(), sched=GR.sched, tol=GR.tol;
  if(GR.waitTap){
    if(now < sched-tol){ grFail(GR.cur,'这一拍按早了'); return; }
    if(now > sched+tol) return;                 /* 已晚，交给超时判定 */
    GR.waitTap=false; clearTimeout(GR.beatTimer);
    grMarkCell(GR.cur,'ok'); grAdvance();
  }else if(GR.waitRest){
    if(now>=sched-tol && now<=sched+tol){
      GR.waitRest=false; clearTimeout(GR.beatTimer);
      grFail(GR.cur,'空拍别敲');
    }
  }
}
function grWin(){
  GR.streak++;
  if(GR.level>GR.best){ GR.best=GR.level; document.getElementById('rBest').textContent=GR.best; }
  document.getElementById('rStreak').textContent=GR.streak;
  document.getElementById('rSub').textContent='✓ 全对！过关，下一关更长更快';
  bumpFrog(document.querySelector('.fv[data-frog="奶跳蛙"]'),'fv-hop-once');
  setTimeout(function(){ if(!GR.run) return; GR.level=Math.min(GR.level+1,GR_DIFF[GR.diff].max); grNext(); },1600);
}
function grFail(i,why){
  GR.phase='over'; GR.waitTap=GR.waitRest=false;
  clearTimeout(GR.beatTimer);
  GR.streak=0;
  document.getElementById('rStreak').textContent='0';
  grMarkCell(i,'bad');
  document.getElementById('rSub').textContent='✗ 第 '+(i+1)+' 拍：'+why+'，这关重来';
  setTimeout(function(){ if(GR.run) grNext(); },1700);
}
function grDraw(beats){
  const box=document.getElementById('rBeats');
  if(!box) return; box.innerHTML='';
  beats.forEach(function(b,i){
    const d=document.createElement('div'); d.className='rbeat'+(b===0?' rest':'');
    d.textContent=i+1;
    box.appendChild(d);
  });
}
function grHighlight(i){
  const box=document.getElementById('rBeats'); if(!box) return;
  const cells=box.children;
  for(let k=0;k<cells.length;k++) cells[k].classList.remove('on');
  if(cells[i]) cells[i].classList.add('on');
}
function grMarkCell(i,cls){
  const box=document.getElementById('rBeats'); if(!box||!box.children[i]) return;
  box.children[i].classList.remove('on');
  box.children[i].classList.add(cls);
}


/* 听音猜音：喇叭出音，按出来；简单1音/中等2音/困难3音递增到5音（和弦） */
const GP={ run:false, level:1, best:1, streak:0, targets:[], done:[],
           tStart:0, tEnd:0, limit:6000, raf:0, locked:false, diff:'easy', phase:'play' };
/* 三档难度：限时；音数由档位决定（见 gpNext） */
const GP_DIFF={
  easy:{time:6000},
  mid:{time:5500},
  hard:{time:3500}
};

/* 可弹的键（noteOf<=127），避开超域 */
function playables(){ const a=[]; for(let i=0;i<15;i++) if(noteOf(i)<=127) a.push(i); return a; }

function gpStart(){
  if(GP.run){ gpStop(); return; }
  GP.run=true; GP.level=1; GP.best=1; GP.streak=0; GP.phase='play';
  if(Net.ready && !mp3Busy()) gmEnsureMidi();   /* 确保在 MIDI 模式，提示音才能响 */
  document.getElementById('bPitch').textContent='结束';
  document.getElementById('pLevel').textContent='1';
  document.getElementById('pStreak').textContent='0';
  document.getElementById('pBest').textContent='1';
  document.getElementById('pTarget').textContent='?';
  document.getElementById('pSub').textContent='准备…';
  document.getElementById('pTime').style.width='100%';
  setTimeout(function(){ if(GP.run) gpNext(); }, 1200);
  log('sy','听音猜音开始'); appSync();
}
function gpStop(){
  GP.run=false; GP.raf=0; GP.targets=[]; GP.locked=false;
  document.getElementById('bPitch').textContent='开始';
  document.getElementById('pTarget').textContent='—';
  document.getElementById('pSub').textContent='已结束，点「开始」重来';
  document.getElementById('pTime').style.width='0%';
  gpRefClear(); appSync();
}
function gpPlayChord(){
  if(!GP.targets.length) return;
  /* 和弦逐个错开 45ms 下发，避免多帧同时挤进 UART 环；每个音只发一次 NoteOn。
     之前 150ms 后补发 NoteOn 会重触发音头，听起来像连响两下，已去掉。 */
  GP.targets.forEach(function(i,k){
    const off=k*45;
    setTimeout(function(){ clueTone(i, 560); }, off);
  });
  log('tx','听音提示：'+GP.targets.map(function(i){ return noteName(noteOf(i)); }).join(' + '));
}
function gpNext(){
  if(!GP.run) return;
  const cfg=GP_DIFF[GP.diff];
  /* 简单固定1音，中等固定2音，困难从3音逐关递增到5音 */
  let n;
  if(GP.diff==='easy') n=1;
  else if(GP.diff==='mid') n=2;
  else n=Math.min(2+GP.level,5);
  const pool=playables(), used=[], targets=[];
  while(targets.length<n && used.length<pool.length){
    const k=pool[Math.floor(Math.random()*pool.length)];
    if(used.indexOf(k)>=0) continue;
    used.push(k); targets.push(k);
  }
  GP.targets=targets; GP.done=[]; GP.locked=false; GP.phase='play';
  GP.limit=cfg.time;
  /* 倒计时从提示音放完后再开始，别让玩家边听边掉时间 */
  const chordMs=(targets.length-1)*45+650;
  GP.tStart=performance.now()+chordMs; GP.tEnd=GP.tStart+GP.limit;
  document.getElementById('pTarget').textContent='?';
  document.getElementById('pSub').textContent='第 '+GP.level+' 关 · 听 '+targets.length+' 个音，按出来';
  document.getElementById('pHintL').textContent=targets.length+' 个音';
  document.getElementById('pTime').style.width='100%';
  gpRefClear();
  if(!GP.raf) GP.raf=requestAnimationFrame(gpLoop);
  gpPlayChord(); appSync();
}
function gpLoop(ts){
  if(!GP.run){ GP.raf=0; return; }
  if(!GP.targets.length || GP.phase==='review'){ GP.raf=requestAnimationFrame(gpLoop); return; }
  const left=GP.tEnd-ts;
  document.getElementById('pTime').style.width=Math.min(100,Math.max(0,left/GP.limit*100))+'%';
  if(left<=0 && !GP.locked) gpJudge(-1);
  GP.raf=requestAnimationFrame(gpLoop);
}
function gpRefClear(){
  const box=document.getElementById('pRef'); if(!box) return;
  const c=box.children;
  for(let i=0;i<c.length;i++) c[i].classList.remove('got','ans');
}
function gpRefMark(ok){
  const box=document.getElementById('pRef'); if(!box) return;
  const c=box.children;
  for(let i=0;i<c.length;i++){
    c[i].classList.remove('got','ans');
    if(GP.targets.indexOf(i)<0) continue;
    if(ok && GP.done.indexOf(i)>=0) c[i].classList.add('got');
    if(!ok) c[i].classList.add('ans');
  }
}
function gpJudge(idx){
  if(!GP.run||GP.locked) return;

  /* 回顾跟按阶段：不计时，把正确的音一个个按对，作为练习再进下一关 */
  if(GP.phase==='review'){
    if(idx>=0 && GP.targets.indexOf(idx)>=0 && GP.done.indexOf(idx)<0){
      GP.done.push(idx); gpRefMark(true);
      if(GP.done.length===GP.targets.length){
        GP.phase='play';
        document.getElementById('pSub').textContent='✓ 跟按完成，下一关';
        setTimeout(function(){ if(GP.run) gpNext(); },1200);
      }
    }
    return;
  }

  if(idx>=0 && GP.targets.indexOf(idx)>=0 && GP.done.indexOf(idx)<0){
    GP.done.push(idx); gpRefMark(true);
    if(GP.done.length===GP.targets.length){
      GP.locked=true; GP.streak++;
      if(GP.level>GP.best){ GP.best=GP.level; document.getElementById('pBest').textContent=GP.best; }
      document.getElementById('pStreak').textContent=GP.streak;
      const names=GP.targets.map(function(i){ return noteName(noteOf(i)); });
      document.getElementById('pTarget').textContent=names.join(' + ');
      document.getElementById('pSub').textContent='✓ 全对！';
      bumpFrog(document.querySelector('.fv[data-frog="奶鸡"]'),'fv-jump-once');
      setTimeout(function(){ if(!GP.run) return; GP.level=Math.min(GP.level+1,5); gpNext(); }, 1500);
    }
    return;
  }

  /* 答错/超时：揭晓答案，留无倒计时的回顾期，先重听一遍，再让玩家跟按正确音 */
  GP.locked=true; GP.streak=0;
  document.getElementById('pStreak').textContent='0';
  const names=GP.targets.map(function(i){ return noteName(noteOf(i)); });
  document.getElementById('pTarget').textContent=names.join(' + ');
  document.getElementById('pSub').textContent=(idx<0?'✗ 超时':'✗ 按错')+'，先听一遍，再跟着按一遍这几个音';
  gpRefMark(false);
  bumpFrog(document.querySelector('.fv[data-frog="奶豆"]'),'fv-wig-once');
  GP.phase='review'; GP.locked=false; GP.done=[];
  document.getElementById('pTime').style.width='0%';
  gpPlayChord();
}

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
      sendKeyNote(i,100,1);
      setTimeout(function(){ sendKeyNote(i,0,0); },120);
    });
    box.appendChild(d);
  }

}

/* =======================================================================
 *  旋律跟弹（按原曲节奏版）
 *  每首歌带自己的：乐器 / 大调 / 八度 / BPM / 音符序列 [[音级0~14, 拍数], ...]
 *  选曲自动切板子参数；示范按拍子弹；跟弹按对后按该音拍数保持再出下一个音
 * ======================================================================= */
const GM_SPEED={slow:1.35, mid:1.0, fast:0.75};   /* 拍长倍率：慢↔快 */
const GM_SONGS=[
  {n:'小星星', inst:0, maj:0, oct:5, bpm:100,
   seq:[[0,1],[0,1],[4,1],[4,1],[5,1],[5,1],[4,2],
        [3,1],[3,1],[2,1],[2,1],[1,1],[1,1],[0,2],
        [4,1],[4,1],[3,1],[3,1],[2,1],[2,1],[1,2],
        [4,1],[4,1],[3,1],[3,1],[2,1],[2,1],[1,2],
        [0,1],[0,1],[4,1],[4,1],[5,1],[5,1],[4,2],
        [3,1],[3,1],[2,1],[2,1],[1,1],[1,1],[0,2]]},
  /* 按 1=C 简谱原谱：主旋律为 C4~A4，结尾「真奇怪」是 2 低音5 1（低音 5 带下加点 = G3）。
     15 键要能弹出 G3，所以用 C 大调、八度 4（范围 C3~C5）：
     1=C4→7  2=D4→8  3=E4→9  4=F4→10  5=G4→11  6=A4→12  低音5=G3→4。 */
  {n:'两只老虎', inst:0, maj:0, oct:4, bpm:112,
   seq:[[7,1],[8,1],[9,1],[7,1],[7,1],[8,1],[9,1],[7,1],
        [9,1],[10,1],[11,2],[9,1],[10,1],[11,2],
        /* 一只没有耳朵：5 6 5 4 是四个八分音符，3 1 各一拍 */
        [11,0.5],[12,0.5],[11,0.5],[10,0.5],[9,1],[7,1],
        [11,0.5],[12,0.5],[11,0.5],[10,0.5],[9,1],[7,1],
        /* 真奇怪：2 5̣ 1 —，5 下面有低音点，要弹低八度的 G3（第 4 格） */
        [8,1],[4,1],[7,2],[8,1],[4,1],[7,2]]},
  /* 按 1=E、4/4 简谱（卓依婷《生日快乐》主歌一段）重写：
     低音点在 5/6/7 下面 → 低5=B3、低6=C#4、低7=D#4，1=E4、2=F#4、3=G#4、4=A4、5=B4。
     用 E 大调、八度 4（E3~E5，15 键）刚好覆盖低5~5；结尾「前途光明」落在 1 上不再突然掉八度。
     音级映射：低5=4 低6=5 低7=6 1=7 2=8 3=9 4=10 5=11。 */
  {n:'生日快乐', inst:0, maj:4, oct:4, bpm:96,
   seq:[[4,0.5],[4,0.5],
        [5,1],[4,2],[7,1],
        [6,3],[4,0.5],[4,0.5],
        [5,1],[4,2],[8,1],
        [7,3],[4,0.5],[4,0.5],
        [11,1],[9,2],[7,0.5],[7,0.5],
        [6,1],[5,2],[10,0.5],[10,0.5],
        [9,1],[7,2],[8,1],
        [7,4]]},
  {n:'欢乐颂', inst:48, maj:0, oct:5, bpm:120,
   seq:[[2,1],[2,1],[3,1],[4,1],[4,1],[3,1],[2,1],[1,1],[0,1],[0,1],[1,1],[2,1],[2,1.5],[1,0.5],[1,2],
        [2,1],[2,1],[3,1],[4,1],[4,1],[3,1],[2,1],[1,1],[0,1],[0,1],[1,1],[2,1],[1,1.5],[0,0.5],[0,2]]},
  /* 慢/中/快三档再乘 1.35/1.0/0.75；默认「慢」实际速度 = bpm/1.35。
     按《茉莉花》江苏民歌 4/4 简谱逐拍重写（含低音 5/6 与附点节奏）：
     用 C 大调、八度 4 演奏（C3~C5，共 15 键；旋律实际在 E4~C5，低音 5/6 = G3/A3 用第 4/5 格），
     原谱低于主音的 5、6 也能完整发声，不再被抬高八度或漏掉。
     音级映射（C 大调 15 键）：低5=4 低6=5 1=7 2=8 3=9 5=11 6=12 1'=14。 */
  {n:'茉莉花', inst:'古筝', maj:0, oct:4, bpm:120,
   seq:[[9,1],[9,0.5],[11,0.5],[12,0.5],[14,0.5],[14,0.5],[12,0.5],
        [11,1],[11,0.5],[12,0.5],[11,2],
        [9,1],[9,0.5],[11,0.5],[12,0.5],[14,0.5],[14,0.5],[12,0.5],
        [11,1],[11,0.5],[12,0.5],[11,2],
        [11,1],[11,1],[11,1],[9,0.5],[11,0.5],
        [12,1],[12,1],[11,2],
        [9,1],[8,0.5],[9,0.5],[11,1],[9,0.5],[8,0.5],
        [7,1],[7,0.5],[8,0.5],[7,2],
        [9,0.5],[8,0.5],[7,0.5],[9,0.5],[8,1.5],[9,0.5],
        [11,1],[12,0.5],[14,0.5],[11,2],
        [8,1],[9,0.5],[11,0.5],[8,0.5],[9,0.5],[7,0.5],[5,0.5],
        [4,2],[5,1],[7,1],
        [8,1.5],[9,0.5],[7,0.5],[8,0.5],[7,0.5],[5,0.5],
        [4,3]]}
];
const GM={run:false, song:0, idx:0, phase:'idle', speed:'slow', timers:[], lastWebIdx:-1, locked:false};

/* 曲目里乐器既可以写 GM 编号，也可以按名字找（防止编号对不上） */
function gmInstIdx(s){
  if(typeof s==='number') return s;
  const k=INST_NAMES.findIndex(function(n){ return n.indexOf(s)>=0; });
  return k<0?0:k;
}
function gmBeatMs(){ const s=GM_SONGS[GM.song]; return (60000/s.bpm)*GM_SPEED[GM.speed]; }

/* 显示「本曲设定」并自动把板子切到这首歌要的 乐器 / 大调 / 八度 */
function gmApplyCfg(silent){
  const s=GM_SONGS[GM.song]; const inst=gmInstIdx(s.inst);
  const need='本曲需要：<b>'+(INST_NAMES[inst]||inst)+'</b> · <b>'+MAJOR_NAMES[s.maj]+' 大调</b> · <b>八度 '+s.oct+'</b>';
  const cfg=document.getElementById('gmCfg');
  let tail='';
  if(mp3Busy()){
    tail='（曲库正在放歌：暂不自动切参数，避免打断音乐）';
  }else if(Net.ready){
    sendParam(P.INSTRUMENT,inst); sendParam(P.MAJOR,s.maj); sendParam(P.OCTAVE,s.oct);
    pIns=inst; pMaj=s.maj; pOct=s.oct; syncParams();
    tail=' <b>✓ 已自动切换</b>';
  }else{
    tail='（还没连上板子：连上后选曲会自动切；也可在「演奏」页手动调好）';
  }
  if(cfg) cfg.innerHTML=need+tail;
  if(!silent) log('sy','旋律跟弹设定：'+GM_SONGS[GM.song].n+' → '+(INST_NAMES[inst]||inst)+' / '+MAJOR_NAMES[s.maj]+'大调 / 八度'+s.oct);
}

function gmClearTimers(){
  GM.timers.forEach(clearTimeout); GM.timers=[];
  gmListenCancel();
  gmNoteOff(); gmHint(-1);
}
function gmNoteOff(){
  if(GM.lastWebIdx>=0){ sendKeyNote(GM.lastWebIdx,0,0); GM.lastWebIdx=-1; }
}
/* 在琴键区给某一格打「hintkey」呼吸高亮（-1 清除） */
function gmHint(idx){
  const keys=document.getElementById('keys'); if(!keys) return;
  const cells=keys.children;
  for(let i=0;i<cells.length;i++) cells[i].classList.toggle('hintkey', i===idx);
}
function gmDraw(){
  const box=document.getElementById('mStrip'); if(!box) return;
  const seq=GM_SONGS[GM.song].seq;
  box.innerHTML='';
  seq.forEach(function(nb,i){
    const k=nb[0], bt=nb[1];
    const d=document.createElement('div');
    d.className='mnote'+(GM.run&&i<GM.idx?' ok':'')+(GM.run&&i===GM.idx&&!GM.locked?' cur':'');
    /* 音符格子宽度跟拍数走：一眼能看出哪里是长音、哪里是快音 */
    const w=Math.max(42, 26+bt*26);
    d.style.flex='none'; d.style.minWidth=w+'px'; d.style.padding='6px '+(bt>=2?'10px':'6px');
    d.innerHTML='<b>'+noteName(noteOf(k))+'</b><s>'+(i+1)+'</s>'+(bt>=1.5?'<span class="beats">'+(bt>=2?('♩×'+bt):'♩·½')+'</span>':'');
    box.appendChild(d);
  });
  const cur=(GM.run&&!GM.locked)?box.children[GM.idx]:null;
  if(cur){ try{ cur.scrollIntoView({block:'nearest',inline:'center',behavior:'smooth'}); }catch(_){} }
}
function gmRenderSongs(){
  const box=document.getElementById('gmSongs'); if(!box) return;
  box.innerHTML='';
  GM_SONGS.forEach(function(s,i){
    const b=document.createElement('button');
    b.textContent=s.n; b.classList.toggle('on',i===GM.song);
    b.addEventListener('click',function(){ gmPick(i); });
    box.appendChild(b);
  });
}

/* 示范/试听播放器：按时间轴单步推进，支持暂停/继续。
   之前是一次性 setTimeout 全排完，暂停不了；切歌还会自动开播。
   现在切歌只切参数和谱面，必须点「听示范」才响；播放中点「暂停」保留进度。 */
const GML={active:false, mode:'', paused:false, timeline:[], total:0, t0:0, elapsed:0, cur:-1, timer:0, offTimer:0};
function gmListenSetBtn(disabled, text){
  const b=document.getElementById('bGmPause');
  if(b){ b.disabled=!!disabled; b.textContent=text||'暂停'; }
}
/* 「跳过示范」只在游戏已开始（GM.run）且正在播 demo 时显示；仅试听时没有可跳过的跟弹流程 */
function gmSkipSet(show){
  const b=document.getElementById('bGmSkip');
  if(b){ b.hidden=!show; b.disabled=!show; }
}
function gmListenCancel(){
  GML.active=false; GML.paused=false; GML.timeline=[]; GML.total=0; GML.elapsed=0; GML.cur=-1;
  clearTimeout(GML.timer); GML.timer=0;
  clearTimeout(GML.offTimer); GML.offTimer=0;
  gmListenSetBtn(true,'暂停');
  gmSkipSet(false);
  gmNoteOff(); gmHint(-1);
}
function gmBuildTimeline(){
  const seq=GM_SONGS[GM.song].seq, beat=gmBeatMs();
  let t=0; const tl=[];
  seq.forEach(function(nb){
    const dur=Math.max(60, nb[1]*beat);
    tl.push({k:nb[0], start:t, dur:dur, sound:dur*0.88});
    t+=dur;
  });
  return {tl:tl, total:t};
}
function gmListenStart(mode){
  gmListenCancel();
  if(mp3Busy()){
    GM.phase='idle'; GM.idx=0;
    document.getElementById('mSub').textContent='曲库正在放歌：示范已静音，不会串音；先到曲库停止再试听/跟弹';
    gmDraw(); return false;
  }
  if(!Net.ready){
    GM.phase='idle';
    document.getElementById('mSub').textContent='还没连上板子：请刷新页面/等顶栏「连接」「STM32」变绿后再点';
    gmDraw(); return false;
  }
  const bt=gmBuildTimeline();
  GML.active=true; GML.mode=mode; GML.paused=false;
  GML.timeline=bt.tl; GML.total=bt.total; GML.elapsed=0; GML.cur=-1;
  GML.t0=performance.now();
  GM.phase=mode; GM.idx=0; GM.locked=false;
  const s=GM_SONGS[GM.song];
  document.getElementById('bGmDemo').textContent='重听';
  gmListenSetBtn(false,'暂停');
  gmSkipSet(mode==='demo' && GM.run);
  document.getElementById('mSub').textContent=(mode==='demo'
    ? '听示范…（《'+s.n+'》，'+s.bpm+' BPM，共 '+s.seq.length+' 个音，可点「跳过示范」直接开始）'
    : '听示范…（仅试听，没开始游戏，可点「暂停」）');
  gmDraw();
  gmListenTick();
  return true;
}
function gmListenTick(){
  if(!GML.active||GML.paused) return;
  clearTimeout(GML.timer); GML.timer=0;
  const now=GML.elapsed+(performance.now()-GML.t0);
  if(now>=GML.total){ gmListenFinish(); return; }
  let idx=-1;
  for(let i=0;i<GML.timeline.length;i++){
    const ev=GML.timeline[i];
    if(now>=ev.start && now<ev.start+ev.dur){ idx=i; break; }
  }
  if(idx!==GML.cur){
    gmNoteOff(); gmHint(-1);
    clearTimeout(GML.offTimer); GML.offTimer=0;
    GML.cur=idx;
    const box=document.getElementById('mStrip');
    if(box){
      for(let c=0;c<box.children.length;c++){
        box.children[c].classList.toggle('ok', c<idx);
        box.children[c].classList.toggle('cur', c===idx);
      }
      if(idx>=0 && box.children[idx]){
        try{ box.children[idx].scrollIntoView({block:'nearest',inline:'center',behavior:'smooth'}); }catch(_){}
      }
    }
    if(idx>=0){
      const ev=GML.timeline[idx];
      GM.idx=idx;
      document.getElementById('mNow').textContent=noteName(noteOf(ev.k));
      const remain=(ev.start+ev.sound)-now;
      if(remain>30 && Net.ready){
        gmNoteOff();
        sendKeyNote(ev.k,100,1); GM.lastWebIdx=ev.k; gmHint(ev.k);
        GML.offTimer=setTimeout(function(){
          if(GML.active&&!GML.paused&&GML.cur===idx){ gmNoteOff(); gmHint(-1); }
        }, remain);
      }
    }
  }
  /* 下一个节拍边界：当前音结束或下一个音开始，取最近的 */
  let nextAt=GML.total;
  if(idx>=0 && GML.timeline[idx]) nextAt=Math.min(nextAt, GML.timeline[idx].start+GML.timeline[idx].dur);
  for(let i=idx+1;i<GML.timeline.length;i++){
    if(GML.timeline[i].start>now){ nextAt=Math.min(nextAt, GML.timeline[i].start); break; }
  }
  GML.timer=setTimeout(gmListenTick, Math.max(20, nextAt-now));
}
function gmListenFinish(){
  const mode=GML.mode;
  GML.active=false; GML.paused=false; GML.timeline=[]; GML.elapsed=0; GML.cur=-1;
  clearTimeout(GML.timer); GML.timer=0; clearTimeout(GML.offTimer); GML.offTimer=0;
  gmNoteOff(); gmHint(-1);
  gmListenSetBtn(true,'暂停');
  gmSkipSet(false);
  if(mode==='demo' && GM.run){
    GM.phase='play'; GM.idx=0; GM.locked=false;
    gmDraw();
    document.getElementById('bGmDemo').textContent='重听';
    gmShowHint();
  }else{
    GM.phase='idle'; GM.idx=0; GM.locked=false;
    gmDraw();
    document.getElementById('mNow').textContent='♪';
    document.getElementById('bGmDemo').textContent='听示范';
    document.getElementById('mSub').textContent='示范结束，点「开始」正式跟弹';
  }
  appSync();
}
/* 游戏开始后的示范阶段：点「跳过示范」立即结束当前示范（暂停中也行），直接进入跟弹 */
function gmSkipDemo(){
  if(!GM.run || !GML.active || GML.mode!=='demo') return;
  gmListenFinish();
  log('sy','跳过示范，直接开始跟弹');
}
function gmListenPause(){
  if(!GML.active) return;
  const btn=document.getElementById('bGmPause');
  if(!GML.paused){
    const now=Math.min(GML.total, GML.elapsed+(performance.now()-GML.t0));
    GML.elapsed=Math.max(0,now);
    GML.paused=true; GML.cur=-1;
    clearTimeout(GML.timer); GML.timer=0;
    clearTimeout(GML.offTimer); GML.offTimer=0;
    gmNoteOff(); gmHint(-1);
    const box=document.getElementById('mStrip');
    if(box){ for(let c=0;c<box.children.length;c++) box.children[c].classList.remove('cur'); }
    if(btn) btn.textContent='继续';
    document.getElementById('mSub').textContent=(GML.mode==='demo'
      ? '已暂停 · 点「继续」接着听，或点「跳过示范」直接开始'
      : '已暂停 · 点「继续」接着听');
  }else{
    GML.paused=false; GML.cur=-1;
    GML.t0=performance.now();
    if(btn) btn.textContent='暂停';
    const s=GM_SONGS[GM.song];
    document.getElementById('mSub').textContent=(GML.mode==='demo'
      ? '听示范…（《'+s.n+'》，'+s.bpm+' BPM，共 '+s.seq.length+' 个音）'
      : '听示范…（仅试听，没开始游戏，可点「暂停」）');
    gmListenTick();
  }
}
function gmPick(i){
  /* 切歌只切歌单和板子参数，不再自动放示范；必须由用户点「听示范」或「开始」 */
  gmClearTimers();
  GM.run=false; GM.phase='idle'; GM.idx=0; GM.locked=false;
  GM.song=i; gmRenderSongs();
  document.getElementById('bGm').textContent='开始';
  document.getElementById('bGmDemo').textContent='听示范';
  document.getElementById('mNow').textContent='♪';
  gmApplyCfg(false);
  gmDraw();
  if(mp3Busy()){
    document.getElementById('mSub').textContent='已选《'+GM_SONGS[i].n+'》：曲库正在放歌，先到曲库停止再试听/跟弹';
  }else{
    document.getElementById('mSub').textContent='已选《'+GM_SONGS[i].n+'》：点「听示范」试听，或点「开始」跟弹';
  }
  appSync();
  log('sy','选曲：'+GM_SONGS[i].n);
}
/* 每次示范/开始前先把板子从 MP3 模式拉回 MIDI 模式并清掉残留音。
   注意：调用前必须先确认 !mp3Busy()，绝不能把用户正在放的曲库音乐抢停。 */
function gmEnsureMidi(){
  if(!Net.ready) return false;
  send(build(0x10,[0]));   /* AUDIO_CTL 0 = 退出 MP3 模式、重新加载 MIDI 补丁 */
  send(build(0x0E,[]));    /* PANIC = 所有通道 All Notes Off */
  return true;
}
function gmShowHint(){
  if(!GM.run||GM.phase!=='play'||GM.locked) return;
  const seq=GM_SONGS[GM.song].seq;
  const nb=seq[GM.idx]; if(!nb) return;
  const k=nb[0];
  if(k<0||k>14) return;
  gmHint(k);
  document.getElementById('mNow').textContent=noteName(noteOf(k));
  document.getElementById('mSub').textContent='第 '+(GM.idx+1)+' / '+seq.length+' 个音 · '+nb[1]+' 拍，按亮起的那一格';
}
function gmStart(){
  if(GM.run){ gmStop(); return; }
  gmClearTimers();
  if(mp3Busy()){
    document.getElementById('mSub').textContent='曲库正在放歌，先到曲库点停止再开始跟弹（不会抢停你的音乐）';
    return;
  }
  gmApplyCfg(false);
  gmEnsureMidi();
  if(!Net.ready){
    document.getElementById('mSub').textContent='还没连上板子：请刷新页面/等顶栏「连接」「STM32」变绿后再开始';
    return;
  }
  GM.run=true; GM.idx=0; GM.locked=false; GM.phase='demo';
  document.getElementById('bGm').textContent='结束';
  gmDraw();
  gmListenStart('demo');
  appSync();
  log('sy','旋律跟弹开始：'+GM_SONGS[GM.song].n);
}
function gmStop(){
  GM.run=false; GM.phase='idle'; GM.locked=false;
  gmClearTimers();
  document.getElementById('bGm').textContent='开始';
  document.getElementById('bGmDemo').textContent='听示范';
  document.getElementById('mNow').textContent='♪';
  document.getElementById('mSub').textContent='已结束，点「开始」再来一遍';
  gmDraw(); appSync();
  log('sy','旋律跟弹结束');
}
function gmWin(){
  document.getElementById('mNow').textContent='🎉';
  document.getElementById('mSub').textContent='弹完啦！《'+GM_SONGS[GM.song].n+'》通关，换一首或点「开始」再来';
  bumpFrog(document.querySelector('.fv[data-frog="奶神"]'),'fv-jump-once');
  GM.run=false; GM.phase='idle'; GM.locked=false; gmClearTimers();
  document.getElementById('bGm').textContent='开始';
  document.getElementById('bGmDemo').textContent='听示范';
  gmDraw(); appSync();
  log('sy','旋律跟弹通关：'+GM_SONGS[GM.song].n);
}
/* 判断玩家按下的一格：对了按拍数保持后再走下一个音；错了红一下提示正确键 */
function gmJudge(idx){
  if(!GM.run||GM.phase!=='play'||GM.locked) return;
  const seq=GM_SONGS[GM.song].seq;
  const nb=seq[GM.idx]; if(!nb) return;
  const want=nb[0];
  const box=document.getElementById('mStrip');
  const cell=box?box.children[GM.idx]:null;
  if(idx!==want){
    if(cell){
      cell.classList.remove('bad'); void cell.offsetWidth; cell.classList.add('bad');
      GM.timers.push(setTimeout(function(){ cell.classList.remove('bad'); }, 420));
    }
    document.getElementById('mSub').textContent='按错啦～正确是亮起的那一格：'+noteName(noteOf(want))+'（第 '+(GM.idx+1)+' 个）';
    gmHint(want);
    return;
  }
  /* 按对了：按这个音的拍数保持一下再进下一个，节奏才跟原曲一致 */
  const hold=Math.max(120, nb[1]*gmBeatMs()*0.92);
  GM.locked=true;
  gmNoteOff();
  if(cell){ cell.classList.remove('cur'); cell.classList.add('ok'); }
  document.getElementById('mNow').textContent=noteName(noteOf(want));
  document.getElementById('mSub').textContent='✓ 对！保持 '+nb[1]+' 拍…';
  GM.idx++;
  GM.timers.push(setTimeout(function(){
    if(!GM.run||GM.phase!=='play') return;
    GM.locked=false;
    if(GM.idx>=seq.length){ gmWin(); return; }
    gmDraw(); gmShowHint();
  }, hold));
}
/* 听示范：不开始游戏时只试听（preview）；游戏进行中重听示范（demo）。
   两种模式都支持暂停/继续，且不会因为切歌自动播放。 */
function gmPreview(){
  /* 曲库正在放歌时不发任何音符/参数：听示范静音，也不打断曲库 */
  if(mp3Busy()){
    gmClearTimers();
    GM.phase='idle'; GM.idx=0;
    document.getElementById('mSub').textContent='曲库正在放歌：听示范已静音（避免串音）；先到曲库点停止再试听';
    gmDraw(); return;
  }
  gmClearTimers();
  gmApplyCfg(false);          /* 试听也自动切乐器/大调/八度 */
  gmEnsureMidi();
  if(GM.run){
    GM.locked=false;
    gmListenStart('demo');
  }else{
    GM.run=false;
    gmListenStart('preview');
  }
}

/* =========================================================================
 * 应用场景同步：任一游戏在跑时上报 APP_STATE(0x12)「游戏中」，
 * STM32 的 OLED 第 1 行就显示「游戏中」；停下后上报 0/0 回待机。
 * 1.5s 心跳重发，保证 Link_AppState 的 4s 有效窗不过期。
 * ========================================================================= */
let gsLast='';
function appSync(){
  let st=0,lvl=0;
  if(GM.run){ st=1; lvl=GM.song+1; }
  else if(GP.run){ st=1; lvl=GP.level; }
  else if(GR.run){ st=1; lvl=GR.level; }
  const key=st+'/'+lvl;
  if(!st && gsLast==='0/0') return;
  gsLast=key;
  send(build(0x12,[st,lvl]));
}

/* =======================================================================
 *  乐器页：128 种 GM 音色列表 + 分类 + 搜索，点格子直接换乐器
 * ======================================================================= */
/* 乐器分类：name=显示名，list=推荐的 GM 编号（0 基），range=[起,止) 或 null=全部 */
const INST_CATS=[
  {name:'常用', list:[0,1,2,4,6,21,22,24,25,27,40,41,42,46,47,48,56,65,68,71,73,74,80,89,107,108]},
  {name:'钢琴', range:[0,8]}, {name:'色彩打击', range:[8,16]}, {name:'风琴', range:[16,24]},
  {name:'吉他', range:[24,32]}, {name:'贝斯', range:[32,40]}, {name:'弦乐', range:[40,48]},
  {name:'合奏', range:[48,56]}, {name:'铜管', range:[56,64]}, {name:'萨克斯/簧管', range:[64,72]},
  {name:'笛子', range:[72,80]}, {name:'合成主音', range:[80,88]}, {name:'合成铺底', range:[88,96]},
  {name:'合成效果', range:[96,104]}, {name:'民族', range:[104,112]}, {name:'打击乐', range:[112,120]},
  {name:'音效', range:[120,128]}, {name:'全部', range:[0,128]}
];
let instCat=0;
function instInCat(i){
  const c=INST_CATS[instCat]; if(!c) return true;
  if(c.list) return c.list.indexOf(i)>=0;
  return i>=c.range[0] && i<c.range[1];
}
function buildInstCats(){
  const box=document.getElementById('instCats'); if(!box) return;
  box.innerHTML='';
  INST_CATS.forEach(function(c,k){
    const b=document.createElement('button');
    b.textContent=c.name; b.classList.toggle('on',k===instCat);
    b.addEventListener('click',function(){
      instCat=k;
      box.querySelectorAll('button').forEach(function(x,j){ x.classList.toggle('on',j===k); });
      filterInst();
    });
    box.appendChild(b);
  });
}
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
  buildInstCats();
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
    const hitCat=instInCat(i);
    const hitQ=!q || name.indexOf(q)>=0 || num.indexOf(q)>=0;
    const hit=hitCat && hitQ;
    cells[i].style.display=hit?'':'none';
    if(hit) shown++;
  }
  const cname=INST_CATS[instCat]?INST_CATS[instCat].name:'全部';
  if(cnt) cnt.textContent='「'+cname+'」显示 '+shown+' / 128 种'+(shown===0?'：这个分类里搜不到，换个词或点「全部」':'');
}
function refreshInstSel(){
  const box=document.getElementById('instGrid');
  if(!box) return;
  const cells=box.children;
  for(let i=0;i<cells.length;i++) cells[i].classList.toggle('on',i===pIns);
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
  if(on){
    bumpFrog(document.getElementById('frogHero'),'fv-hop-once');
    var fm=document.querySelector('.fv[data-frog="奶鼠"]'); if(fm) bumpFrog(fm,'fv-jump-once');
    var fe=document.querySelector('.fv[data-frog="大耳奶兜"]'); if(fe) bumpFrog(fe,'fv-wig-once');
  }

  if(on){ gpJudge(idx); grTap(); gmJudge(idx); }
}

/* =========================================================================
 *  绑定
 * ======================================================================= */
function bindSlider(id,pid,fn){
  const s=document.getElementById(id);
  s.addEventListener('input',function(){ fn(s.value); });
  s.addEventListener('change',function(){ sendParam(pid,parseInt(s.value,10)); });
}
bindSlider('sOct',P.OCTAVE,   v=>{document.getElementById('vOct').textContent=v+' ('+OCT_NAMES[v]+')';});
bindSlider('sMaj',P.MAJOR,    v=>{document.getElementById('vMaj').textContent=MAJOR_NAMES[v]+' 大调';});
bindSlider('sExp',P.EXPRESSION,v=>{document.getElementById('vExp').textContent=v;});
bindSlider('sVol',P.VOLUME,   v=>{document.getElementById('vVol').textContent=v;});
bindSlider('sRev',P.REVERB,   v=>{document.getElementById('vRev').textContent=(+v)?v:'关';});
bindSlider('sEar',P.EARSPEAKER,v=>{document.getElementById('vEar').textContent=EAR_NAMES[v&3];});

/* 演奏页「乐器」行不再放 0~127 滑块，改去乐器页按分类挑 */
(function(){
  const b=document.getElementById('bInsGo');
  if(b) b.addEventListener('click',function(){
    const t=document.querySelector('.tabs button[data-tab="inst"]');
    if(t) t.click();
    window.scrollTo({top:0,behavior:'smooth'});
  });
})();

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
document.getElementById('bMp3Up').addEventListener('click',function(){ if(libBlocked('上传')) return; document.getElementById('mp3In').click(); });
document.getElementById('bMp3Refresh').addEventListener('click',loadMp3);
document.getElementById('mp3In').addEventListener('change',function(){ if(libBlocked('上传')){ this.value=''; return; } upMp3(this.files); this.value=''; });
document.getElementById('bMp3Cancel').addEventListener('click',abortUpload);
document.getElementById('bFsCancel').addEventListener('click',abortUpload);

document.getElementById('bUp').addEventListener('click',function(){ if(libBlocked('上传')) return; document.getElementById('fileIn').click(); });
document.getElementById('bRefresh').addEventListener('click',loadSongs);
document.getElementById('fileIn').addEventListener('change',function(){
  if(libBlocked('上传')){ this.value=''; return; }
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

document.getElementById('bPitch').addEventListener('click',gpStart);
document.getElementById('bRhythm').addEventListener('click',grStart);
document.getElementById('bReplay').addEventListener('click',function(){ if(GP.run) gpPlayChord(); });

/* 难度三档选择：切换后下一关生效 */
function bindSeg(id,set){
  const box=document.getElementById(id);
  box.querySelectorAll('button').forEach(function(b){
    b.addEventListener('click',function(){
      box.querySelectorAll('button').forEach(function(x){ x.classList.remove('on'); });
      b.classList.add('on'); set(b.dataset.d);
    });
  });
}
bindSeg('gpDiff',function(d){ GP.diff=d; });
bindSeg('grDiff',function(d){ GR.diff=d; });
bindSeg('gmSpeed',function(d){ GM.speed=d; });
document.getElementById('bGm').addEventListener('click',gmStart);
document.getElementById('bGmDemo').addEventListener('click',gmPreview);
document.getElementById('bGmPause').addEventListener('click',gmListenPause);
  document.getElementById('bGmSkip').addEventListener('click',gmSkipDemo);
gmRenderSongs();
gmDraw();
gmApplyCfg(true);
/* 应用状态心跳：游戏在跑时每 1.5s 重发 APP_STATE，OLED 顶栏才不会被 4s 有效窗刷回待机 */
setInterval(appSync,1500);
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

/* === 奶氏家族：奶蛙官网角色原图抠图（去掉豆奶），WebP base64 内嵌，离线热点可用。
   不集中展示：每只按 data-frog 名字嵌在各自的位置（顶栏/欢迎条/屏幕/各卡片标题/搜索框等）=== */
const FROG_IMG=[["奶蛙","data:image/webp;base64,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"],["小奶蛙","data:image/webp;base64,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"],["奶蛋","data:image/webp;base64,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"],["奶鼠","data:image/webp;base64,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"],["奶粉","data:image/webp;base64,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"],["奶狗","data:image/webp;base64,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"],["奶豆","data:image/webp;base64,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"],["奶屎","data:image/webp;base64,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"],["奶鸡","data:image/webp;base64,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"],["奶格玛","data:image/webp;base64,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"],["奶猫","data:image/webp;base64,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"],["奶鱼","data:image/webp;base64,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"],["大耳奶兜","data:image/webp;base64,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"],["奶神","data:image/webp;base64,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"],["奶天使","data:image/webp;base64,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"],["奶跳蛙","data:image/webp;base64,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"]];
const FROGS={}; FROG_IMG.forEach(function(f){ FROGS[f[0]]=f[1]; });
function buildFrogs(){
  document.querySelectorAll('img[data-frog]').forEach(function(im){
    var s=FROGS[im.getAttribute('data-frog')];
    if(s) im.src=s;
  });
}
/* 一次性小动作：点一下 / 按键 / 得分时蹦一下，平时各自有循环动画 */
function bumpFrog(el,cls){
  if(!el) return;
  el.classList.remove(cls); void el.offsetWidth; el.classList.add(cls);
  clearTimeout(el._bt);
  el._bt=setTimeout(function(){ el.classList.remove(cls); },560);
}
document.addEventListener('click',function(e){
  var t=e.target;
  if(t && t.classList && t.classList.contains('fv')) bumpFrog(t,'fv-hop-once');
});
/* === 奶氏家族结束 === */

/* =========================================================================
 *  启动
 * ======================================================================= */
buildFrogs(); buildKeys(); buildInstGrid(); syncParams(); setDot('dStm',null);

/* 从 /api 拿曲库和 MP3 列表：只有页面由板子自己提供时才有意义，
   挂在公网（GitHub Pages）上这些接口不存在，直接跳过，免得日志一屏红。 */
const ON_LOCAL = (location.protocol!=='https:') && /^(192\.168\.|10\.|127\.|localhost$)/.test(location.hostname||'');
if(ON_LOCAL){ setDot('dWifi',true); connect(); loadSongs(); loadMp3(); }
else{
  setDot('dWifi',null);                      /* 线上页面本来就不走 WiFi，灯留着熄灭就行，别报红吓人 */
  const chip=document.getElementById('netChip'); if(chip) chip.textContent=(bleSupported()?'未连接':'仅热点')+' · v1220i';
  log('sy','线上页面：点右上角「蓝牙」连接板子');
  if(!bleSupported()){ bleLamp(false); log('er','当前浏览器没有 Web Bluetooth：点「蓝牙」会弹出替代方案（热点页或换 Chrome/Edge）'); }
  /* 曲库 / 上传走的是板子自己的 HTTP 接口，线上页读不到：直接把“读取中…”换成说明 */
  const libTip='仅热点可用';
  const mi=document.getElementById('mp3Info'); if(mi) mi.textContent=libTip;
  const fi=document.getElementById('fsInfo'); if(fi) fi.textContent=libTip;
  const cap=document.getElementById('mp3Cap'); if(cap) cap.textContent='线上蓝牙模式只支持演奏、游戏、乐器和设置；看/放/传曲库请连板子热点 WiFi「MIDI-Keyboard」（密码 midi123456）后打开 http://192.168.4.1';
  const mb=document.getElementById('mp3songs'); if(mb) mb.innerHTML='<div class="empty">蓝牙通道只转发演奏与状态帧，读不到板子上的 MP3 文件。要用曲库请走热点页 http://192.168.4.1</div>';
  const sb=document.getElementById('songs'); if(sb) sb.innerHTML='<div class="empty">同上：MIDI 曲库请到热点页 http://192.168.4.1 使用</div>';
}

document.getElementById('btnBle').addEventListener('click',bleClick);
/* 引导面板的两个按钮：复制链接（剪贴板 API 不可用时退回复选区）、关闭 */
(function(){
  const ok=document.getElementById('bhOk'), cp=document.getElementById('bhCopy'), box=document.getElementById('bleHelp');
  if(ok) ok.addEventListener('click',function(){ if(box) box.classList.remove('show'); });
  if(box) box.addEventListener('click',function(e){ if(e.target===box) box.classList.remove('show'); });
  if(cp) cp.addEventListener('click',function(){
    const url=location.href;
    const done=function(){ cp.textContent='已复制 ✓'; setTimeout(function(){ cp.textContent='复制本页链接'; },1800); };
    const fallback=function(){
      const ta=document.createElement('textarea'); ta.value=url; ta.style.position='fixed'; ta.style.opacity='0';
      document.body.appendChild(ta); ta.select();
      let good=false; try{ good=document.execCommand('copy'); }catch(e){}
      document.body.removeChild(ta);
      if(good) done(); else { prompt('长按复制本页链接：', url); }
    };
    if(navigator.clipboard && navigator.clipboard.writeText) navigator.clipboard.writeText(url).then(done, fallback);
    else fallback();
  });
})();

setInterval(function(){ bleLampSync(); if(listenBusy) return; if(!Net.ready){ setDot('dStm',null); return; } if(Date.now()-lastRxTs>2500) setDot('dStm',false); },500);
setInterval(function(){ if(mp3Playing) pollMp3(); },5000);
window.addEventListener('beforeunload',function(){
  bleWant=false;
  if(bleRetryT){ clearTimeout(bleRetryT); bleRetryT=null; }
  wsStop();
  if(Net.dev){ try{Net.dev.gatt.disconnect();}catch(e){} }
});

log('sy', ON_LOCAL ? '页面已加载，正在连接 WebSocket…' : '页面已加载（线上模式，蓝牙待连接）');
</script>
</body>
</html>

)rawliteral";

#endif
