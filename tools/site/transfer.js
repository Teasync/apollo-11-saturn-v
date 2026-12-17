// Shared by the scene loader and both JavaScript film transports.
async function checkedFetch(url,{bytes,hash},signal,progress){
    const target=new Uint8Array(bytes);
    let err;
    for(let tries=0;tries<3;tries++){
        if(signal.aborted)throw signal.reason;
        // A mobile handover can leave a fetch alive without a final chunk.
        // Reset on progress so a slow working connection can take its time.
        const attempt=new AbortController();
        const cancel=()=>attempt.abort();
        signal.addEventListener('abort',cancel,{once:true});
        let stall=setTimeout(cancel,30000);
        try{
            const response=await fetch(url,{signal:attempt.signal,cache:tries?'reload':'force-cache',credentials:'same-origin'});
            if(!response.ok||!response.body)throw Error('HTTP '+response.status);
            const reader=response.body.getReader();
            let at=0;
            for(;;){
                const {value,done}=await reader.read();
                if(done)break;
                clearTimeout(stall);
                stall=setTimeout(cancel,30000);
                if(at+value.length>bytes){reader.cancel();throw Error('Invalid response size')}
                target.set(value,at);
                at+=value.length;
                progress?.(at);
            }
            if(at!==bytes)throw Error('Incomplete response');
            if(globalThis.crypto?.subtle){
                const digest=new Uint8Array(await crypto.subtle.digest('SHA-256',target));
                const actual=[...digest].map(k=>k.toString(16).padStart(2,'0')).join('');
                if(actual!==hash)throw Error('Checksum mismatch');
            }
            if(signal.aborted)throw signal.reason;
            return target;
        }catch(error){
            err=error;
            if(!signal.aborted&&tries<2)await new Promise(done=>setTimeout(done,300*(tries+1)));
        }finally{
            clearTimeout(stall);
            signal.removeEventListener('abort',cancel);
        }
    }
    if(signal.aborted)throw signal.reason;
    throw err;
}
