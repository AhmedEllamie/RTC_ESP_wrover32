/*
 * Webpage template for RTC setup UI.
 */
#pragma once

static const char WEBPAGE_TEMPLATE[] = R"rawliteral(
<!DOCTYPE html>
<html><head><meta name="viewport" content="width=device-width,initial-scale=1">
<title>RTC Set Time</title>
<style>
*{box-sizing:border-box}
body{
  margin:0;
  font-family:Arial,sans-serif;
  background:#1a1a2e;
  color:#eee;
}
.page{
  max-width:420px;
  margin:0 auto;
  padding:1rem;
}
.card{
  background:#16213e;
  border:1px solid #0f3460;
  border-radius:12px;
  padding:1rem;
  margin:.9rem 0;
}
h1{
  margin:.2rem 0 .5rem 0;
  color:#e94560;
  font-size:1.4rem;
}
.subtitle{
  margin:0;
  color:#b8c7ff;
  font-size:.9rem;
}
.current{
  color:#e94560;
  font-size:1.15rem;
  font-weight:700;
}
label{
  display:block;
  margin-bottom:.45rem;
  color:#b8c7ff;
  font-size:.92rem;
}
input[type=datetime-local]{
  width:100%;
  padding:.7rem .75rem;
  border:1px solid #0f3460;
  border-radius:8px;
  background:#1a1a2e;
  color:#eee;
  font-size:1rem;
}
.actions{
  display:grid;
  gap:.6rem;
  margin-top:.75rem;
}
button{
  width:100%;
  border:none;
  border-radius:8px;
  padding:.7rem .9rem;
  font-size:.96rem;
  font-weight:600;
  cursor:pointer;
  transition:background-color .2s ease, transform .04s ease;
}
button:active{transform:translateY(1px)}
.btn-primary{background:#e94560;color:#fff}
.btn-primary:hover{background:#c73e54}
.btn-secondary{background:#0f3460;color:#fff}
.btn-secondary:hover{background:#0c2b4f}
.msg{
  min-height:1.2rem;
  color:#4ecca3;
  font-size:.92rem;
}
.msg.error{color:#ff6b6b}
.msg.pending{color:#ffd166}
.kv{
  display:flex;
  gap:.4rem;
  margin:.3rem 0;
  font-size:.86rem;
  word-break:break-word;
}
.key{color:#b8c7ff;min-width:64px}
</style></head><body>
<main class="page">
  <h1>RTC Date/Time</h1>
  <p class="subtitle">Set your RTC quickly from this page.</p>

  <section class="card">
    <div class="current">Current: <span id="currentTime">{{CURRENT_TIME}}</span></div>
  </section>

  <section class="card">
    <form id="setForm" method="post" action="/set">
      <label for="dt">Set date & time</label>
      <input id="dt" type="datetime-local" name="dt" value="{{INPUT_DATETIME}}" step="1">
      <div class="actions">
        <button id="btnManual" class="btn-primary" type="submit">Set Time Manually</button>
        <button id="btnClientNow" class="btn-secondary" type="button" onclick="setFromClientNow()">Use This Device Current Time</button>
      </div>
    </form>
  </section>

<script>
function pad2(v){return v<10?"0"+v:v;}
function formatRtcDate(d){
  return d.getFullYear() + "-" + pad2(d.getMonth()+1) + "-" + pad2(d.getDate()) +
         " " + pad2(d.getHours()) + ":" + pad2(d.getMinutes()) + ":" + pad2(d.getSeconds());
}
function parseRtcDate(text){
  // Expected format: YYYY-MM-DD HH:MM:SS
  const m = text.match(/^(\d{4})-(\d{2})-(\d{2}) (\d{2}):(\d{2}):(\d{2})$/);
  if(!m) return null;
  return new Date(
    Number(m[1]),
    Number(m[2]) - 1,
    Number(m[3]),
    Number(m[4]),
    Number(m[5]),
    Number(m[6])
  );
}
let rtcDisplayDate = null;
let isSubmitting = false;
let isSyncingNow = false;
const debugRate = {};
function debugAllow(key, minMs){
  const now = Date.now();
  const last = debugRate[key] || 0;
  if(now - last < minMs) return false;
  debugRate[key] = now;
  return true;
}
function setStatus(message, state){
  const status = document.getElementById("statusMsg");
  status.textContent = message || "";
  status.className = "msg" + (state ? " " + state : "");
}
function setSubmitting(enabled){
  isSubmitting = enabled;
  document.getElementById("btnManual").disabled = enabled;
  document.getElementById("btnClientNow").disabled = enabled;
}
async function syncRtcNow(){
  if(isSyncingNow || isSubmitting) return;
  isSyncingNow = true;
  try{
    const res = await fetch("/now", { cache: "no-store" });
    if(!res.ok){
      if(debugAllow("H1_now_non_ok_" + res.status, 1500)){
        // #region agent log
        fetch('http://127.0.0.1:7889/ingest/11ac1495-41f4-49a7-bb95-93f29e2963b0',{method:'POST',headers:{'Content-Type':'application/json','X-Debug-Session-Id':'580c5f'},body:JSON.stringify({sessionId:'580c5f',runId:'pre-fix',hypothesisId:'H1',location:'src/webpage_template.h:syncRtcNow',message:'/now returned non-200',data:{status:res.status,isSubmitting:isSubmitting,isSyncingNow:isSyncingNow},timestamp:Date.now()})}).catch(()=>{});
        // #endregion
      }
      return;
    }
    const data = await res.json().catch(function(){ return {}; });
    if(!data.ok || !data.now){
      if(debugAllow("H4_now_invalid_payload", 1500)){
        // #region agent log
        fetch('http://127.0.0.1:7889/ingest/11ac1495-41f4-49a7-bb95-93f29e2963b0',{method:'POST',headers:{'Content-Type':'application/json','X-Debug-Session-Id':'580c5f'},body:JSON.stringify({sessionId:'580c5f',runId:'pre-fix',hypothesisId:'H4',location:'src/webpage_template.h:syncRtcNow',message:'/now payload invalid',data:{hasOk:typeof data.ok !== "undefined",hasNow:typeof data.now !== "undefined"},timestamp:Date.now()})}).catch(()=>{});
        // #endregion
      }
      return;
    }
    const parsed = parseRtcDate(String(data.now).trim());
    if(parsed){
      rtcDisplayDate = parsed;
      document.getElementById("currentTime").textContent = formatRtcDate(rtcDisplayDate);
    }
  }catch(_err){
    if(debugAllow("H3_now_fetch_throw", 1500)){
      // #region agent log
      fetch('http://127.0.0.1:7889/ingest/11ac1495-41f4-49a7-bb95-93f29e2963b0',{method:'POST',headers:{'Content-Type':'application/json','X-Debug-Session-Id':'580c5f'},body:JSON.stringify({sessionId:'580c5f',runId:'pre-fix',hypothesisId:'H3',location:'src/webpage_template.h:syncRtcNow',message:'/now fetch threw',data:{name:_err && _err.name ? _err.name : '',message:_err && _err.message ? _err.message : ''},timestamp:Date.now()})}).catch(()=>{});
      // #endregion
    }
    // Ignore transient polling failures.
  }finally{
    isSyncingNow = false;
  }
}
async function submitDtValue(dtValue){
  if(isSubmitting) return;
  const input = document.getElementById("dt");
  input.value = dtValue.slice(0,16);
  setSubmitting(true);
  setStatus("Saving time to RTC...", "pending");
  // #region agent log
  fetch('http://127.0.0.1:7889/ingest/11ac1495-41f4-49a7-bb95-93f29e2963b0',{method:'POST',headers:{'Content-Type':'application/json','X-Debug-Session-Id':'580c5f'},body:JSON.stringify({sessionId:'580c5f',runId:'pre-fix',hypothesisId:'H2',location:'src/webpage_template.h:submitDtValue',message:'submit start',data:{dtLength:dtValue.length},timestamp:Date.now()})}).catch(()=>{});
  // #endregion
  try{
    const res = await fetch("/set?ajax=1", {
      method: "POST",
      headers: {"Content-Type":"application/x-www-form-urlencoded"},
      body: "dt=" + encodeURIComponent(dtValue),
      cache: "no-store"
    });
    const data = await res.json().catch(function(){ return {}; });
    if(!res.ok || !data.ok){
      // #region agent log
      fetch('http://127.0.0.1:7889/ingest/11ac1495-41f4-49a7-bb95-93f29e2963b0',{method:'POST',headers:{'Content-Type':'application/json','X-Debug-Session-Id':'580c5f'},body:JSON.stringify({sessionId:'580c5f',runId:'pre-fix',hypothesisId:'H2',location:'src/webpage_template.h:submitDtValue',message:'submit non-ok response',data:{status:res.status,okFlag:!!data.ok,error:data.error || ''},timestamp:Date.now()})}).catch(()=>{});
      // #endregion
      throw new Error(data.error || "Request failed");
    }
    setStatus("Time updated.", "");
    await syncRtcNow();
  }catch(err){
    if(debugAllow("H3_set_fetch_throw", 1500)){
      // #region agent log
      fetch('http://127.0.0.1:7889/ingest/11ac1495-41f4-49a7-bb95-93f29e2963b0',{method:'POST',headers:{'Content-Type':'application/json','X-Debug-Session-Id':'580c5f'},body:JSON.stringify({sessionId:'580c5f',runId:'pre-fix',hypothesisId:'H3',location:'src/webpage_template.h:submitDtValue',message:'submit fetch threw',data:{name:err && err.name ? err.name : '',message:err && err.message ? err.message : ''},timestamp:Date.now()})}).catch(()=>{});
      // #endregion
    }
    const message = "Failed to update time. Check connection and retry.";
    setStatus(message, "error");
  }finally{
    setSubmitting(false);
  }
}
function setFromClientNow(){
  const now = new Date();
  const dtFull = now.getFullYear() + "-" + pad2(now.getMonth()+1) + "-" + pad2(now.getDate()) +
                 "T" + pad2(now.getHours()) + ":" + pad2(now.getMinutes()) + ":" + pad2(now.getSeconds());
  submitDtValue(dtFull);
}
window.addEventListener("DOMContentLoaded", function(){
  const currentEl = document.getElementById("currentTime");
  rtcDisplayDate = parseRtcDate(currentEl.textContent.trim());
  syncRtcNow();
  setInterval(syncRtcNow, 1000);
  const form = document.getElementById("setForm");
  form.addEventListener("submit", function(e){
    e.preventDefault();
    const input = document.getElementById("dt");
    let value = input.value || "";
    if(value.length === 16) value += ":00";
    if(!value){
      setStatus("Please choose a date/time first.", "error");
      return;
    }
    submitDtValue(value);
  });
});
</script>
  <div class="card">
    <div id="statusMsg" class="msg">{{STATUS_MSG}}</div>
  </div>

  <section class="card">
    <strong>Last received</strong>
    <div class="kv"><span class="key">Serial:</span><span>{{LAST_SERIAL}}</span></div>
    <div class="kv"><span class="key">Web set:</span><span>{{LAST_WEB_SET}}</span></div>
  </section>
</main>
</body></html>
)rawliteral";
