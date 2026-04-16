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
function tickRtcDisplay(){
  if(!rtcDisplayDate) return;
  rtcDisplayDate = new Date(rtcDisplayDate.getTime() + 1000);
  document.getElementById("currentTime").textContent = formatRtcDate(rtcDisplayDate);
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
async function submitDtValue(dtValue){
  if(isSubmitting) return;
  const input = document.getElementById("dt");
  input.value = dtValue.slice(0,16);
  setSubmitting(true);
  setStatus("Saving time to RTC...", "pending");
  const controller = new AbortController();
  const timeout = setTimeout(function(){ controller.abort(); }, 5000);
  try{
    const res = await fetch("/set?ajax=1", {
      method: "POST",
      headers: {"Content-Type":"application/x-www-form-urlencoded"},
      body: "dt=" + encodeURIComponent(dtValue),
      signal: controller.signal
    });
    const data = await res.json().catch(function(){ return {}; });
    if(!res.ok || !data.ok){
      throw new Error(data.error || "Request failed");
    }
    setStatus("Time updated.", "");
    rtcDisplayDate = parseRtcDate(formatRtcDate(new Date(
      Number(dtValue.slice(0,4)),
      Number(dtValue.slice(5,7)) - 1,
      Number(dtValue.slice(8,10)),
      Number(dtValue.slice(11,13)),
      Number(dtValue.slice(14,16)),
      Number(dtValue.slice(17,19) || 0)
    )));
    if(rtcDisplayDate){
      document.getElementById("currentTime").textContent = formatRtcDate(rtcDisplayDate);
    }
  }catch(err){
    const message = (err && err.name === "AbortError")
      ? "Timed out while saving. Please retry."
      : "Failed to update time. Check connection and retry.";
    setStatus(message, "error");
  }finally{
    clearTimeout(timeout);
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
  if(rtcDisplayDate){
    setInterval(tickRtcDisplay, 1000);
  }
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
