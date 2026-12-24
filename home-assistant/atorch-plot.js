/* ATORCH S1BW. Local Lovelace card. CSV remains on HA. */
class AtorchPlot extends HTMLElement {
  constructor(){
    super();
    const r=this.attachShadow({mode:"open"});
    r.innerHTML=`<style>
    ha-card{display:block;padding:18px;color:var(--primary-text-color)}
    .line{display:flex;align-items:center;gap:9px;flex-wrap:wrap}
    strong{font-size:18px;font-weight:500;flex:1}
    button,a{color:var(--primary-text-color);background:var(--secondary-background-color);border:none;padding:9px 13px;border-radius:16px;font:inherit;cursor:pointer;text-decoration:none}
    button[aria-pressed=true]{background:#00796b;color:white}
    #rec{background:#a83037;color:white}#rec:disabled{opacity:.4}
    #state{font-size:13px;color:var(--secondary-text-color);margin:10px 0}
    canvas{display:block;width:100%;height:354px;margin:10px 0}
    [hidden]{display:none}
    </style><ha-card><div class="line"><strong>ATORCH · S1BW</strong><button id="rec" disabled>● Запис</button><a hidden id="csv">CSV ↓</a></div>
    <div id="state"></div><div class="line"><button data-m="5">5 хв</button><button data-m="30">30 хв</button><button data-m="60">1 год</button><button data-m="180">3 год</button></div>
    <canvas aria-label="Напруга, струм і потужність"></canvas><div id="hint"></div></ha-card>`;
    this.el=id=>r.getElementById(id);
    this.minutes=30;this.rows=[];this.bytes=0;this.file="";
    this.el("rec").onclick=()=>this.h.callService("input_boolean","toggle",{entity_id:"input_boolean.atorch_record"});
    for(const b of r.querySelectorAll("[data-m]"))b.onclick=()=>{this.minutes=+b.dataset.m;this.draw()};
    this.resize=new ResizeObserver(()=>this.draw());
  }
  setConfig(c){this.config=c}
  getCardSize(){return 10}
  connectedCallback(){this.resize.observe(this);clearInterval(this.timer);this.timer=setInterval(()=>this.load(),5000);this.load()}
  disconnectedCallback(){clearInterval(this.timer);this.resize.disconnect()}
  set hass(h){
    this.h=h;
    const s=h.states["sensor.atorch_s1bw_log"], control=h.states["input_boolean.atorch_record"];
    this.on=control?.state==="on";
    this.el("rec").disabled=!control||!s;
    this.el("rec").textContent=this.on?"■ Стоп":"● Запис";
    this.el("state").textContent=s?s.state+" · "+s.attributes.rows+" рядків · "+(h.states["sensor.atorch_s1bw_release"]?.state||""):"Немає зв’язку з atorch_s1bw";
    const file=s?.attributes.file||"";
    if(!/^atorch_\d{8}_\d{6}_[a-f0-9]{12}\.csv$/.test(file))return;
    if(file!==this.file){
      this.file=file;this.rows=[];this.bytes=0;
      this.url="/local/atorch/logs/"+file;
      const a=this.el("csv");a.href=this.url;a.download=file;a.hidden=false;
      this.load();
    }else if(s.attributes.rows!==this.n){this.n=s.attributes.rows;this.load()}
  }
  async load(){
    if(!this.file||this.busy||!this.isConnected)return;
    const file=this.file;this.busy=true;
    try{
      const resp=await fetch(this.url,{cache:"no-store",headers:{Range:this.bytes?"bytes="+this.bytes+"-":"bytes=-1500000"}});
      if(resp.status===416)return;
      if(!resp.ok)throw Error();
      const data=new Uint8Array(await resp.arrayBuffer());
      if(file!==this.file)return;
      const start=resp.status===206?Number(resp.headers.get("Content-Range")?.match(/bytes (\d+)-/)?.[1]):0;
      if(!Number.isFinite(start))throw Error();
      const end=data.lastIndexOf(10)+1;
      if(!end)return;
      const lines=new TextDecoder().decode(data.subarray(0,end)).split("\n");
      if(start!==this.bytes||start===0){this.rows=[];lines.shift()}
      for(const line of lines){
        const p=line.trim().replaceAll(",",".").split(";");
        if(p.length!==6)continue;
        const m=/^(\d{2})\.(\d{2})\.(\d{4}) (\d{2}):(\d{2}):(\d{2})$/.exec(p[0]);
        // Kyiv wall clock on a timezone-independent axis. Old CSV uses UTC.
        const t=m?Date.UTC(+m[3],+m[2]-1,+m[1],+m[4],+m[5],+m[6]):Date.parse(p[0]);
        if(!Number.isFinite(t))continue;
        this.wallTime=!!m;
        const row=[t,+p[3],+p[4],+p[5],+p[2]];
        if(row.every(Number.isFinite))this.rows.push(row);
      }
      this.bytes=start+end;
      this.rows=this.rows.slice(-20000);
      this.draw()
    }catch{this.el("hint").textContent="Не вдалося прочитати CSV"}
    finally{this.busy=false;if(file!==this.file)this.load()}
  }
  draw(){
    const root=this.shadowRoot;
    root.querySelectorAll("[data-m]").forEach(b=>b.setAttribute("aria-pressed",String(+b.dataset.m===this.minutes)));
    const c=root.querySelector("canvas"),w=c.clientWidth;
    if(w<120)return;
    const dpr=window.devicePixelRatio||1;c.width=w*dpr;c.height=354*dpr;
    const ctx=c.getContext("2d");ctx.scale(dpr,dpr);
    const tip=this.el("hint"),color=getComputedStyle(this.el("state")).color;
    if(!this.rows.length){tip.textContent="Натисни «Запис» і дочекайся перших даних";return}
    const last=this.rows.at(-1),end=last[0],start=Math.max(this.rows[0][0],end-this.minutes*60000);
    const rows=this.rows.filter(a=>a[0]>=start);
    const time=t=>new Date(t).toLocaleTimeString("uk-UA",{timeZone:this.wallTime?"UTC":"Europe/Kyiv"});
    const x=t=>54+(t-start)*(w-60)/Math.max(1,end-start);
    ["Напруга","Струм","Потужність"].forEach((label,i)=>{
      const k=i+1,top=i*107,values=rows.map(a=>a[k]);
      let lo=Math.min(...values),hi=Math.max(...values);
      const pad=Math.max([.1,.001,.01][i],(hi-lo)*.07);
      lo=Math.max(0,lo-pad);hi+=pad;
      const y=v=>top+93-62*(v-lo)/(hi-lo),ink=["#c48713","#168e87","#6185d8"][i];
      ctx.font="600 14px sans-serif";ctx.fillStyle=ink;ctx.textAlign="left";ctx.fillText(label,0,top+17);
      ctx.textAlign="right";ctx.fillText(last[k].toFixed([2,3,2][i])+" "+["В","А","Вт"][i],w-3,top+17);
      ctx.font="11px sans-serif";ctx.fillStyle=color;
      for(const v of [lo,hi]){
        ctx.fillText(v.toFixed(i===1?3:2),50,y(v)+4);
        ctx.fillStyle="rgba(140,150,160,.32)";ctx.fillRect(54,y(v),w-60,1);ctx.fillStyle=color
      }
      ctx.strokeStyle=ink;ctx.lineWidth=1.7;ctx.beginPath();
      let prev=0;
      for(const row of rows){
        const X=x(row[0]),Y=y(row[k]);
        if(!prev||row[0]-prev>2500||row[4]>2500||!row[4])ctx.moveTo(X,Y);
        else ctx.lineTo(X,Y);
        prev=row[0];
      }
      ctx.stroke();ctx.fillStyle=ink;ctx.beginPath();ctx.arc(x(end),y(last[k]),3,0,2*Math.PI);ctx.fill()
    });
    ctx.textAlign="left";ctx.fillStyle=color;ctx.fillText(time(start),54,338);
    ctx.textAlign="right";ctx.fillText(time(end),w-2,338);
    tip.textContent=rows.length+" точок · останній інтервал "+(last[4]||"—")+" мс";
  }
}
if(!customElements.get("atorch-plot"))customElements.define("atorch-plot",AtorchPlot);

/* Firmware file from the phone or PC to HA. It only puts the file into place, the update is started separately. */
class AtorchFirmware extends HTMLElement {
  constructor(){
    super();
    const r=this.attachShadow({mode:"open"});
    r.innerHTML=`<style>
    ha-card{display:block}
    button{display:flex;align-items:center;gap:16px;width:100%;box-sizing:border-box;padding:10px 16px 10px 18px;border:none;background:none;color:var(--primary-text-color);font:inherit;text-align:start;cursor:pointer;border-radius:8px}
    button:hover,button:focus-visible{background:rgba(180,205,235,.08)}
    button:disabled{opacity:.5;cursor:default}
    ha-icon{color:var(--state-icon-color,#44739e);flex:none}
    b{display:block;font-size:14px;font-weight:500}
    #note{display:block;margin-top:2px;font-size:12px;color:var(--secondary-text-color);overflow-wrap:anywhere}
    #note.bad{color:var(--error-color,#db4437)}
    </style><ha-card><button id="pick"><ha-icon icon="mdi:folder-upload-outline"></ha-icon><span><b>Вибрати файл прошивки</b><span id="note" role="status"></span></span></button><input id="file" type="file" accept=".bin" hidden></ha-card>`;
    this.el=id=>r.getElementById(id);
    this.el("pick").onclick=()=>this.el("file").click();
    this.el("file").onchange=e=>{const f=e.target.files[0];e.target.value="";if(f)this.send(f)};
    this.say("Файл atorch_s1bw_v…_ota.bin");
  }
  setConfig(c){this.config=c}
  getCardSize(){return 1}
  set hass(h){this.h=h}
  say(text,bad){this.el("note").textContent=text;this.el("note").classList.toggle("bad",!!bad)}
  async send(file){
    if(file.size!==528384)return this.say("Це не файл _ota.bin для S1BW: має бути 528384 байти, а тут "+file.size,true);
    this.el("pick").disabled=true;this.say("Завантажую й перевіряю…");
    try{
      const resp=await this.h.fetchWithAuth("/api/atorch_s1bw/firmware",{method:"POST",headers:{"Content-Type":"application/octet-stream"},body:file});
      const data=await resp.json().catch(()=>({}));
      if(!resp.ok)return this.say(data.message||(resp.status===404?"Онови atorch_s1bw і перезапусти HA":"Помилка "+resp.status),true);
      this.say("Готово: "+data.version+" перевірено. Тепер це доступна версія. Далі дозволь оновлення й запусти його.");
    }catch{this.say("Немає зв’язку з HA, файл не завантажено",true)}
    finally{this.el("pick").disabled=false}
  }
}
if(!customElements.get("atorch-firmware"))customElements.define("atorch-firmware",AtorchFirmware);
