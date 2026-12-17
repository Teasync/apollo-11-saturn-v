// Prepare up to two future keys in order along the current trajectory.
// A stale result can never change a frame. FlowCache asks for the exact
// time and falls back to the inline decoder on jumps or a slow worker.
const smokeWorkerURL='/*WORKER*/';
class PadAhead{
    constructor([width,height,depth]){
        this.dryBytes=height*depth*((width>255?2:1)+.25);
        this.ready=new Map();
        this.todo=[];this.recycle=[];
        this.hits=0;this.misses=0;
        this.failed=typeof Worker==='undefined';
    }
    stop(){
        clearTimeout(this.idle);
        this.idle=null;
        this.worker?.terminate();this.worker=null;
        this.busy=null;
        this.ready.clear();this.todo=[];this.recycle=[];
    }
    fallback(){
        this.stop();this.failed=true;
    }
    open(){
        if(this.worker||this.failed)return;
        try{
            const worker=this.worker=new Worker(smokeWorkerURL);
            worker.onmessage=({data})=>{
                if(worker!==this.worker)return;
                const task=this.busy;
                this.busy=null;
                if(!task||task.time!==data.time||data.error)return this.fallback();
                if(this.keep.has(task.time))this.ready.set(task.time,data);
                else this.give(data);
                this.dispatch();
            };
            worker.onmessageerror=worker.onerror=event=>{
                event.preventDefault?.();
                if(this.worker===worker)this.fallback();
            };
        }catch{this.fallback()}
    }
    give(field){
        if(field&&this.recycle.length<2)this.recycle.push(field.storage);
    }
    take(time){
        const result=this.ready.get(time);
        if(result){this.ready.delete(time);this.hits++}
        else if(this.worker)this.misses++;
        return result;
    }
    dispatch(){
        if(!this.worker||this.busy||this.ready.size>=2)return;
        const key=this.todo.find(row=>row.bytes&&!this.ready.has(row.time));
        if(!key)return;
        this.busy=key;
        // A record is a view of a much larger decompressed block. Copy
        // just the record and transfer the detached buffer to the worker.
        const bytes=key.bytes.slice(),storage=this.recycle.pop();
        try{
            this.worker.postMessage({time:key.time,bytes,storage},storage?[bytes.buffer,storage]:[bytes.buffer]);
        }catch{this.fallback()}
    }
    plan(rows,t,rate){
        if(this.failed)return;
        if(t< -8||t>20.5||Math.abs(rate)>2){
            if(this.worker)this.stop();
            return;
        }
        this.open();
        if(!this.worker)return;
        if(this.idle){clearTimeout(this.idle);this.idle=null}
        if(!rate){
            // While the main thread draws the freshly requested time,
            // warm its neighbours for a possible resume. Otherwise the
            // first visible frame races a cold Wasm decoder on a seek.
            rate=this.previousRate||1;
            this.idle=setTimeout(()=>this.stop(),5500);
        }else this.previousRate=rate;
        let i=0;
        while(i+2<rows.length&&rows[i+1].time<=t)i++;
        const begin=t<rows[0].time?0:i+2;
        // The delay before ignition is useful pre-roll. Early records
        // with no wet runs already match the two resident clear textures.
        // Spend the decoder budget on the first keys that contain fluid.
        this.todo=[];
        for(let k=rate>0?begin:i-1;rows[k]&&this.todo.length<2;k+=rate>0?1:-1){
            if(rows[k].bytes?.byteLength!==this.dryBytes)this.todo.push(rows[k]);
        }
        this.keep=new Set([rows[i].time,rows[i+1].time,...this.todo.map(x=>x.time)]);
        for(const [time,record] of this.ready){
            if(!this.keep.has(time)){this.give(record);this.ready.delete(time)}
        }
        this.dispatch();
    }
}
