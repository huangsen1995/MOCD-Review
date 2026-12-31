// Keep the Windows Studio message format. Each tab can only cancel its own job.
window.mocdHost = (() => {
    let current, receive;
    async function postMessage(message) {
        if (message === 'cancel') {
            if (current) await fetch('cancel/' + current, {method: 'POST'}).catch(() => {});
            return;
        }
        const bytes = crypto.getRandomValues(new Uint8Array(16));
        current = Array.from(bytes, x => x.toString(16).padStart(2, '0')).join('');
        let data;
        try {
            const response = await fetch('run/' + current, {
                method: 'POST', body: message.slice(message.indexOf('\n') + 1)
            });
            if (!response.ok) throw Error('Request failed');
            data = await response.json();
        } catch {
            data = {sourceJob: true, error: '本机诊断服务无法响应。请确认终端中的 MOCD 仍在运行。'};
        }
        current = null;
        receive({data});
    }
    return {postMessage, addEventListener(type, fn) { if (type === 'message') receive = fn; }};
})();
