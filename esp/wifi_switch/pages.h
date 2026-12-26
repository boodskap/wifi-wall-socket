// Made by make_pages.py from page.html and settings.html. Change those, not this.
#pragma once
#include <Arduino.h>
static const char PAGE[] PROGMEM = R"PAGE(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Wi-Fi switch</title>
<style>
:root{--b:#f4f1ea;--c:#fff;--t:#22252b;--s:#5f6570;--l:#e2ded4;--a:#2f6fde;color-scheme:light dark}
@media(prefers-color-scheme:dark){:root{--b:#15171b;--c:#1f2228;--t:#eceae5;--s:#a3a9b4;--l:#33373f;--a:#5b93f5}}
*{box-sizing:border-box}body{margin:0 auto;max-width:26rem;padding:1.2rem;background:var(--b);color:var(--t);font:16px/1.45 system-ui,sans-serif}
h1{font-size:1.1rem;margin:0;text-align:center}h2{font-size:1rem;margin:0 0 .6rem}
section{background:var(--c);border-radius:18px;padding:1rem;margin-top:1rem}
#p{display:block;margin:1.4rem auto .8rem;width:11rem;height:11rem;border-radius:50%;border:7px solid var(--l);background:var(--c);color:var(--t);font-size:1.7rem;font-weight:600}
#p.on{border-color:var(--a);color:var(--a)}
#i,#m{text-align:center;color:var(--s);margin:.2rem 0;min-height:1.4em}#m{color:var(--t);font-weight:600}
.r{display:flex;gap:.5rem;align-items:center;flex-wrap:wrap}.r+.r{margin-top:.6rem}
button,input,select{font:inherit;color:inherit;border:1px solid var(--l);background:var(--b);border-radius:10px;padding:.5rem .7rem;min-height:2.75rem}
input[type=number]{width:5.2rem}button{cursor:pointer}.go{background:var(--a);border-color:var(--a);color:#fff}
@media(prefers-color-scheme:dark){.go{color:#0d1016}}
.d label{flex:1;text-align:center;border:1px solid var(--l);border-radius:10px;padding:.55rem 0;font-size:.85rem}.d input{position:absolute;opacity:0}
.d label:has(:checked){border-color:var(--a);color:var(--a);font-weight:600}
:focus-visible,.d label:focus-within{outline:3px solid var(--a);outline-offset:2px}
li{display:flex;justify-content:space-between;align-items:center;gap:.5rem;padding:.3rem 0;border-top:1px solid var(--l)}ul{list-style:none;margin:0 0 .8rem;padding:0}
</style></head><body>
<h1 id="n">Wi-Fi switch</h1><button id="p" aria-pressed="false">...</button><p id="m" role="status"></p><p id="i"></p>
<section><h2>Countdown</h2><div class="r"><select id="cw" aria-label="What to do"><option value="1">On now, off after</option><option value="0">Off now, on after</option></select><input id="cn" type="number" min="1" max="1440" value="30" aria-label="Minutes"> min <button id="cg" class="go">Start</button></div></section>
<section><h2>Timers</h2><ul id="l"></ul>
<div class="r"><select id="to" aria-label="On or off"><option value="1">On</option><option value="0">Off</option></select><select id="tk" aria-label="When"><option value="t">at</option><option value="sunset">at sunset</option><option value="sunrise">at sunrise</option></select><input id="tt" type="time" value="18:30" aria-label="Time"></div>
<div class="r d" id="d"></div><div class="r"><button id="tg" class="go">Add timer</button></div></section>
<section><h2>Always switch off after</h2><div class="r"><input id="an" type="number" min="0" max="1440" value="0" aria-label="Minutes, 0 is never"> min (0 = never) <button id="ag">Save</button></div></section>
<p style="text-align:center"><a id="st" href="settings" hidden style="color:inherit">Settings</a></p>
<script>
var D=["MON","TUE","WED","THU","FRI","SAT","SUN"],on=false,said=0,$=function(i){return document.getElementById(i)};
D.forEach(function(x){var l=document.createElement("label"),c=document.createElement("input");c.type="checkbox";c.value=x;c.checked=true;l.append(c,x[0]+x[1].toLowerCase());$("d").append(l)});
function rpc(m,p){return fetch("/rpc/"+m,{method:"POST",headers:{"Content-Type":"application/json"},body:JSON.stringify(p||{})}).then(function(r){return r.json().then(function(j){if(!r.ok)throw Error(j.message||r.status);return j})})}
function say(t){$("m").textContent=t;said=Date.now()}
function run(b,f){b.disabled=true;f().then(function(t){say(t||"")}).catch(function(e){say("That didn't work: "+e.message)}).then(function(){b.disabled=false;look()})}
function look(){return Promise.all([rpc("Switch.GetStatus",{id:0}),fetch("state").then(function(r){return r.json()})]).then(function(a){var s=a[0],x=a[1];on=s.output;$("n").textContent=document.title=x.name;
$("p").textContent=on?"On":"Off";$("p").className=on?"on":"";$("p").setAttribute("aria-pressed",on);
var t=(typeof s.apower=="number"?Math.round(s.apower)+" W, limit ":typeof s.current=="number"?s.current.toFixed(1)+" A, limit ":"Limit ")+x.max_a+" A";$("st").hidden=!x.settings;if(s.temperature)t+=", "+Math.round(s.temperature.tC)+" \u00b0C inside";
if(s.timer_started_at){var e=new Date((s.timer_started_at+s.timer_duration)*1000);t+=". "+(on?"Off":"On")+" at "+e.toTimeString().slice(0,5)}
$("i").textContent=t;if(x.note)$("m").textContent="It switched off: "+x.note;else if(Date.now()-said>6000)$("m").textContent=""}).catch(function(){$("m").textContent="No connection to the switch"})}
function text(j){var f=j.timespec.split(" "),w=f[f.length-1],s=/^@(sunset|sunrise)/.exec(f[0]),d=w=="*"||w.split(",").length==7?"every day":w.split(",").map(function(x){return x[0]+x.slice(1).toLowerCase()}).join(" ");
return (j.calls[0].params.on?"On at ":"Off at ")+(s?s[1]:("0"+f[2]).slice(-2)+":"+("0"+f[1]).slice(-2))+", "+d}
function list(){return rpc("Schedule.List").then(function(r){var l=$("l");l.textContent="";(r.jobs||[]).forEach(function(j){if(!j.calls||!j.calls[0]||j.calls[0].method.toLowerCase()!="switch.set")return;
var i=document.createElement("li"),s=document.createElement("span"),b=document.createElement("button");s.textContent=text(j);b.textContent="Remove";b.setAttribute("aria-label","Remove "+s.textContent);b.onclick=function(){run(b,function(){return rpc("Schedule.Delete",{id:j.id}).then(list)})};i.append(s,b);l.append(i)});
if(!l.firstChild){var i=document.createElement("li");i.textContent="No timers yet";l.append(i)}})}
$("p").onclick=function(){run(this,function(){return rpc("Switch.Set",{id:0,on:!on}).then(function(){})})};
$("cg").onclick=function(){var n=+$("cn").value,w=$("cw").value=="1";run(this,function(){if(!(n>0&&n<=1440))return Promise.reject(Error("choose 1 to 1440 minutes"));return rpc("Switch.Set",{id:0,on:w,toggle_after:n*60}).then(function(){return "Countdown started"})})};
$("tk").onchange=function(){$("tt").hidden=this.value!="t"};
$("tg").onclick=function(){var d=[].map.call(document.querySelectorAll("#d :checked"),function(c){return c.value}).join(","),k=$("tk").value,t=$("tt").value.split(":");run(this,function(){if(!d)return Promise.reject(Error("choose a day"));if(k=="t"&&t.length<2)return Promise.reject(Error("choose a time"));
return rpc("Schedule.Create",{enable:true,timespec:(k=="t"?"0 "+ +t[1]+" "+ +t[0]:"@"+k+"+00h00m")+" * * "+d,calls:[{method:"Switch.Set",params:{id:0,on:$("to").value=="1"}}]}).then(list).then(function(){return "Timer added"})})};
$("ag").onclick=function(){var n=+$("an").value;run(this,function(){if(!(n>=0&&n<=1440))return Promise.reject(Error("choose 0 to 1440 minutes"));return rpc("Switch.SetConfig",{id:0,config:n?{auto_off:true,auto_off_delay:n*60}:{auto_off:false}}).then(function(){return "Saved"})})};
look();list();rpc("Switch.GetConfig",{id:0}).then(function(c){$("an").value=c.auto_off?Math.round(c.auto_off_delay/60):0});setInterval(look,3000);
</script></body></html>)PAGE";
static const char SETTINGS_PAGE[] PROGMEM = R"PAGE(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Settings</title>
<style>
:root{--b:#f4f1ea;--c:#fff;--t:#22252b;--s:#5f6570;--l:#e2ded4;--a:#2f6fde;color-scheme:light dark}
@media(prefers-color-scheme:dark){:root{--b:#15171b;--c:#1f2228;--t:#eceae5;--s:#a3a9b4;--l:#33373f;--a:#5b93f5}}
*{box-sizing:border-box}body{margin:0 auto;max-width:26rem;padding:1.2rem;background:var(--b);color:var(--t);font:16px/1.45 system-ui,sans-serif}
h1{font-size:1.1rem;margin:0;text-align:center}h2{font-size:1rem;margin:0 0 .6rem}
section{background:var(--c);border-radius:18px;padding:1rem;margin-top:1rem}
#p{display:block;margin:1.4rem auto .8rem;width:11rem;height:11rem;border-radius:50%;border:7px solid var(--l);background:var(--c);color:var(--t);font-size:1.7rem;font-weight:600}
#p.on{border-color:var(--a);color:var(--a)}
#i,#m{text-align:center;color:var(--s);margin:.2rem 0;min-height:1.4em}#m{color:var(--t);font-weight:600}
.r{display:flex;gap:.5rem;align-items:center;flex-wrap:wrap}.r+.r{margin-top:.6rem}
button,input,select{font:inherit;color:inherit;border:1px solid var(--l);background:var(--b);border-radius:10px;padding:.5rem .7rem;min-height:2.75rem}
input[type=number]{width:5.2rem}button{cursor:pointer}.go{background:var(--a);border-color:var(--a);color:#fff}
@media(prefers-color-scheme:dark){.go{color:#0d1016}}
.d label{flex:1;text-align:center;border:1px solid var(--l);border-radius:10px;padding:.55rem 0;font-size:.85rem}.d input{position:absolute;opacity:0}
.d label:has(:checked){border-color:var(--a);color:var(--a);font-weight:600}
:focus-visible,.d label:focus-within{outline:3px solid var(--a);outline-offset:2px}
li{display:flex;justify-content:space-between;align-items:center;gap:.5rem;padding:.3rem 0;border-top:1px solid var(--l)}ul{list-style:none;margin:0 0 .8rem;padding:0}
label{display:block;margin-top:.7rem;color:var(--s);font-size:.9rem}section input,section select{display:block;width:100%;margin-top:.2rem;color:var(--t);font-size:1rem}section input[type=number]{width:100%}.r label{flex:1}a{color:inherit}small{color:var(--s)}
</style></head><body>
<h1>Settings</h1><p id="m" role="status"></p>
<form id="f">
<section><h2>Name and Wi-Fi</h2>
<label>Name <input id="name" maxlength="40" required></label>
<label>Your home's Wi-Fi (2.4 GHz) <input id="ssid" maxlength="32" required autocapitalize="off" autocomplete="off"></label>
<label>Wi-Fi password <input id="key" type="password" maxlength="63" autocomplete="off"></label>
<label>New password for this page <input id="password" type="password" minlength="8" maxlength="63" autocomplete="new-password"></label>
<small>You will be asked for it with the user name admin.</small></section>
<section><h2>Time and place</h2>
<label>Time zone <select id="tz"><option value="IST-5:30">India</option><option value="NPT-5:45">Nepal</option><option value="BDT-6">Bangladesh</option><option value="GST-4">Gulf</option><option value="SGT-8">Singapore, Malaysia</option><option value="GMT0BST,M3.5.0/1,M10.5.0">United Kingdom</option><option value="CET-1CEST,M3.5.0,M10.5.0/3">Central Europe</option><option value="EST5EDT,M3.2.0,M11.1.0">US East</option><option value="PST8PDT,M3.2.0,M11.1.0">US West</option><option value="UTC0">UTC</option></select></label>
<div class="r"><label>Latitude <input id="lat" type="number" step="any" min="-90" max="90"></label><label>Longitude <input id="lon" type="number" step="any" min="-180" max="180"></label></div>
<small>Only for timers at sunset and sunrise. Chennai is 13.08 and 80.27.</small></section>
<section><h2>Boodskap (optional)</h2>
<label>Your Space's address for Things <input id="url" type="url" placeholder="https://" autocapitalize="off"></label>
<label>The Thing's token <input id="token" type="password" autocomplete="off"></label></section>
<p style="text-align:center"><button id="s" class="go">Save and restart</button></p></form>
<section id="u" hidden><h2>New program</h2><input id="bin" type="file" accept=".bin" aria-label="Program file"><div class="r" style="margin-top:.6rem"><button id="ub">Load it</button></div></section>
<p style="text-align:center"><a href="./">Back</a></p><p id="i"></p>
<script>
var $=function(i){return document.getElementById(i)},have={};
function say(t){$("m").textContent=t;scrollTo(0,0)}
function ask(u,o){return fetch(u,o).then(function(r){return r.json().then(function(j){if(!r.ok)throw Error(j.message||r.status);return j})})}
ask("config").then(function(c){have=c;["name","ssid","url"].forEach(function(k){$(k).value=c[k]||""});
if(![].some.call($("tz").options,function(o){return o.value==c.tz}))$("tz").add(new Option(c.tz,c.tz));$("tz").value=c.tz;
if(c.lat!=null){$("lat").value=c.lat;$("lon").value=c.lon}
if(c.has_password){$("password").placeholder=$("key").placeholder="Unchanged";$("u").hidden=false}else $("password").required=true;
if(c.has_token)$("token").placeholder="Unchanged";
$("i").textContent="Address: http://"+c.address+". Program of "+c.built+(c.boodskap?". Boodskap answered "+c.boodskap:"")}).catch(function(e){say("That didn't work: "+e.message)});
$("f").onsubmit=function(e){e.preventDefault();var b={};["name","ssid","key","password","tz","url","token"].forEach(function(k){b[k]=$(k).value.trim()});
if(b.ssid==have.ssid&&!b.key)delete b.key;["lat","lon"].forEach(function(k){if($(k).value!=="")b[k]=+$(k).value});
$("s").disabled=true;ask("config",{method:"POST",headers:{"Content-Type":"application/json"},body:JSON.stringify(b)}).then(function(r){say("Saved. It restarts. Then open http://"+r.address+" in your home's Wi-Fi.")}).catch(function(e){$("s").disabled=false;say("That didn't work: "+e.message)})};
$("ub").onclick=function(){var f=$("bin").files[0],d=new FormData,b=this;if(!f)return say("Choose a file first");d.append("program",f);b.disabled=true;say("Loading. Leave it on.");
ask("update",{method:"POST",headers:{"X-Switch":"1"},body:d}).then(function(){say("Loaded. It restarts.")}).catch(function(e){b.disabled=false;say("That didn't work: "+e.message)})};
</script></body></html>)PAGE";
