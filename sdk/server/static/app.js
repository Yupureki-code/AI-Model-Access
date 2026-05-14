const API = '/api';
let sessions = [], currentId = null;
let availableModels = [];
let isGenerating = false;
let isCancelled = false;
let activeStreamReader = null;
let lastUserMessage = '';

const { markedHighlight } = globalThis.markedHighlight;

marked.use(markedHighlight({
    emptyLangClass: 'hljs',
    langPrefix: 'hljs language-',
    highlight(code, lang) {
        const language = hljs.getLanguage(lang) ? lang : 'plaintext';
        return hljs.highlight(code, { language }).value;
    }
}));

marked.setOptions({
    breaks: true,
    gfm: true
});

function renderMarkdown(text) {
    if (!text) return '';
    return marked.parse(text);
}

function truncate(text, maxLen) {
    if (!text) return 'New Chat';
    const firstLine = text.split('\n')[0].replace(/[#*_`~>]/g, '').trim();
    if (firstLine.length <= maxLen) return firstLine;
    return firstLine.substring(0, maxLen) + '...';
}

function formatGroupLabel(date) {
    const now = new Date();
    const d = new Date(date * 1000);
    const today = new Date(now.getFullYear(), now.getMonth(), now.getDate());
    const msgDay = new Date(d.getFullYear(), d.getMonth(), d.getDate());
    const diffDays = Math.floor((today - msgDay) / 86400000);
    if (diffDays === 0) return 'Today';
    if (diffDays === 1) return 'Yesterday';
    if (diffDays < 7) return 'Last 7 Days';
    if (diffDays < 30) return 'Last 30 Days';
    return d.getFullYear() + '-' + String(d.getMonth() + 1).padStart(2, '0');
}

async function loadModels() {
    try {
        const res = await fetch(API + '/models');
        if (!res.ok) return;
        availableModels = await res.json();
        const select = document.getElementById('model-select');
        select.innerHTML = '<option value="">-- Select Model --</option>';
        availableModels.forEach(m => {
            const opt = document.createElement('option');
            opt.value = m.name;
            opt.textContent = m.name;
            opt.dataset.provider = m.provider;
            opt.dataset.endpoint = m.endpoint;
            select.appendChild(opt);
        });
    } catch (e) {}
}

async function loadSessions() {
    try {
        const res = await fetch(API + '/sessions');
        sessions = await res.json();
        await fetchSessionTitles();
        renderSidebar();
    } catch (e) {
        showError('Failed to load sessions: ' + e.message);
    }
}

function renderSidebar() {
    const list = document.getElementById('session-list');
    const enriched = sessions.map(s => ({
        ...s,
        _title: truncate(s.last_message || s.model_name || 'New Chat', 24)
    }));
    let html = '';
    let lastGroup = '';
    for (const s of enriched) {
        const group = formatGroupLabel(s.updated_at);
        if (group !== lastGroup) {
            html += `<div class="session-group">${escapeHtml(group)}</div>`;
            lastGroup = group;
        }
        const active = s.id === currentId ? ' active' : '';
        html += `<div class="session-item${active}" data-id="${s.id}" onclick="selectSession('${s.id}')">
            <div class="session-title">${escapeHtml(s._title)}</div>
        </div>`;
    }
    list.innerHTML = html;
}

async function fetchSessionTitles(sids) {
    for (const s of sessions) {
        if (s.last_message !== undefined) continue;
        try {
            const res = await fetch(API + '/sessions/' + s.id);
            if (!res.ok) continue;
            const data = await res.json();
            const msgs = data.messages || [];
            s.last_message = msgs.length > 0 ? msgs[msgs.length - 1].content : '';
        } catch(e) {}
    }
}

async function createSession() {
    const select = document.getElementById('model-select');
    const selected = select.options[select.selectedIndex];
    if (!select.value) {
        showError('Please select a model first');
        return;
    }
    const provider = selected.dataset.provider || 'OLLAMA';
    const endpoint = selected.dataset.endpoint || 'http://localhost:11434';
    const modelName = select.value.replace(/^Ollama-/, '');
    try {
        const res = await fetch(API + '/sessions', {
            method: 'POST', headers: {'Content-Type':'application/json'},
            body: JSON.stringify({model_name: modelName, provider: provider, endpoint: endpoint})
        });
        if (!res.ok) throw new Error('Failed to create session');
        const s = await res.json();
        s.last_message = '';
        sessions.unshift(s);
        await selectSession(s.id);
    } catch (e) {
        showError('Failed to create session: ' + e.message);
    }
}

async function selectSession(id) {
    try {
        currentId = id;
        const res = await fetch(API + '/sessions/' + id);
        if (!res.ok) throw new Error('Session not found');
        const session = await res.json();
        document.getElementById('chat-title').textContent = session.model_name || 'Chat';
        renderMessages(session.messages || []);
        const sess = sessions.find(s => s.id === id);
        if (sess && session.messages && session.messages.length > 0) {
            sess.last_message = session.messages[session.messages.length - 1].content;
        }
        renderSidebar();
    } catch (e) {
        showError('Failed to load session: ' + e.message);
    }
}

function renderMessages(msgs) {
    const container = document.getElementById('messages');
    container.innerHTML = '';
    msgs.forEach(m => {
        const div = document.createElement('div');
        div.className = 'message ' + m.role;
        const bubble = document.createElement('div');
        bubble.className = 'bubble';
        if (m.role === 'assistant') {
            bubble.innerHTML = renderMarkdown(m.content);
        } else {
            bubble.textContent = m.content;
        }
        div.appendChild(bubble);
        container.appendChild(div);
    });
    container.scrollTop = container.scrollHeight;
}

function appendMessage(role, content) {
    const div = document.createElement('div');
    div.className = 'message ' + role;
    const bubble = document.createElement('div');
    bubble.className = 'bubble';
    if (role === 'assistant' && content) {
        bubble.innerHTML = renderMarkdown(content);
    } else {
        bubble.textContent = content;
    }
    div.appendChild(bubble);
    document.getElementById('messages').appendChild(div);
    document.getElementById('messages').scrollTop = document.getElementById('messages').scrollHeight;
    return bubble;
}

function showRetryBelowBubble() {
    const container = document.getElementById('messages');
    const lastAssistant = container.querySelector('.message.assistant:last-child');
    if (lastAssistant) {
        lastAssistant.querySelector('.bubble').innerHTML = '<em style="color:var(--text-tertiary)">Generation cancelled</em>';
        const retryDiv = document.createElement('div');
        retryDiv.className = 'message assistant';
        retryDiv.innerHTML = '<button class="retry-btn" onclick="retryLastMessage()">↻ Retry</button>';
        lastAssistant.after(retryDiv);
    }
    container.scrollTop = container.scrollHeight;
}

function removeRetryButton() {
    document.querySelectorAll('.retry-btn').forEach(b => {
        b.closest('.message')?.remove();
    });
}

async function sendMessage() {
    const input = document.getElementById('msg-input');
    const content = input.value.trim();
    if (!content || !currentId) return;
    input.value = '';
    lastUserMessage = content;
    appendMessage('user', content);
    removeRetryButton();
    setGenerating(true);

    try {
        const res = await fetch(API + '/sessions/' + currentId + '/messages', {
            method: 'POST', headers: {'Content-Type':'application/json'},
            body: JSON.stringify({content})
        });
        if (!res.ok) throw new Error('Message send failed');
        const reply = await res.json();

        if (isCancelled) {
            await deleteLastAssistant();
            showRetryBelowBubble();
        } else {
            const bubble = appendMessage('assistant', '');
            bubble.innerHTML = renderMarkdown(reply.content || '(empty)');
        }
    } catch (e) {
        if (!isCancelled) {
            showError('Failed to send message: ' + e.message);
            showRetryBelowBubble();
        }
    } finally {
        setGenerating(false);
    }
}

function sendMessageStream() {
    const input = document.getElementById('msg-input');
    const content = input.value.trim();
    if (!content || !currentId) return;
    input.value = '';
    lastUserMessage = content;
    appendMessage('user', content);
    removeRetryButton();
    const bubble = appendMessage('assistant', '');
    setGenerating(true);

    fetch(API + '/sessions/' + currentId + '/messages/stream', {
        method: 'POST', headers: {'Content-Type':'application/json'},
        body: JSON.stringify({content})
    }).then(response => {
        if (!response.ok) throw new Error('Stream request failed');
        const reader = response.body.getReader();
        activeStreamReader = reader;
        const decoder = new TextDecoder();
        let buffer = '';
        let accumulated = '';

        function read() {
            reader.read().then(({done, value}) => {
                if (done) {
                    activeStreamReader = null;
                    if (!isCancelled) {
                        bubble.innerHTML = renderMarkdown(accumulated);
                        document.getElementById('messages').scrollTop = document.getElementById('messages').scrollHeight;
                    }
                    setGenerating(false);
                    return;
                }
                buffer += decoder.decode(value, {stream:true});
                const parts = buffer.split('\n\n');
                buffer = parts.pop();
                for (const part of parts) {
                    if (part.startsWith('data: ')) {
                        const data = part.slice(6);
                        if (data === '[DONE]') {
                            activeStreamReader = null;
                            if (!isCancelled) {
                                bubble.innerHTML = renderMarkdown(accumulated);
                                document.getElementById('messages').scrollTop = document.getElementById('messages').scrollHeight;
                            }
                            setGenerating(false);
                            return;
                        }
                        try {
                            const json = JSON.parse(data);
                            if (json.content !== undefined) {
                                accumulated += json.content;
                            }
                        } catch(e) {
                            accumulated += data;
                        }
                        if (!isCancelled) {
                            bubble.innerHTML = renderMarkdown(accumulated);
                            document.getElementById('messages').scrollTop = document.getElementById('messages').scrollHeight;
                        }
                    }
                }
                read();
            }).catch(() => {
                activeStreamReader = null;
                if (!isCancelled) {
                    showError('Stream connection lost');
                }
                setGenerating(false);
            });
        }
        read();
    }).catch(e => {
        if (!isCancelled) {
            showError('Failed to start stream: ' + e.message);
        }
        setGenerating(false);
        showRetryBelowBubble();
    });
}

async function cancelGeneration() {
    if (!isGenerating) return;
    isCancelled = true;

    if (activeStreamReader) {
        try { activeStreamReader.cancel(); } catch(e) {}
        activeStreamReader = null;
    }

    await deleteLastAssistant();
    showRetryBelowBubble();
    setGenerating(false);
}

async function deleteLastAssistant() {
    if (!currentId) return;
    try {
        await fetch(API + '/sessions/' + currentId + '/messages/last-assistant', {method: 'DELETE'});
    } catch (e) {}
}

async function retryLastMessage() {
    if (!lastUserMessage || !currentId) return;
    removeRetryButton();
    const container = document.getElementById('messages');
    const lastMsg = container.querySelector('.message.assistant:last-child');
    if (lastMsg && lastMsg.querySelector('.retry-btn')) {
        lastMsg.remove();
    }
    const cancelled = container.querySelector('.message.assistant:last-child');
    if (cancelled) cancelled.remove();

    handleSend();
}

function setGenerating(val) {
    isGenerating = val;
    const sendBtn = document.getElementById('btn-send');
    const cancelBtn = document.getElementById('btn-cancel');
    const msgInput = document.getElementById('msg-input');
    if (val) {
        sendBtn.style.display = 'none';
        cancelBtn.style.display = 'inline-flex';
        msgInput.disabled = true;
    } else {
        sendBtn.style.display = 'inline-flex';
        cancelBtn.style.display = 'none';
        msgInput.disabled = false;
        msgInput.focus();
        isCancelled = false;
    }
}

function escapeHtml(s) {
    if (!s) return '';
    return s.replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;');
}

function showError(msg) {
    const div = document.createElement('div');
    div.className = 'message error';
    const bubble = document.createElement('div');
    bubble.className = 'bubble';
    bubble.textContent = msg;
    div.appendChild(bubble);
    document.getElementById('messages').appendChild(div);
    document.getElementById('messages').scrollTop = document.getElementById('messages').scrollHeight;
    setTimeout(() => div.remove(), 8000);
}

async function deleteSession() {
    if (!currentId) return;
    try {
        await fetch(API + '/sessions/' + currentId, {method:'DELETE'});
        sessions = sessions.filter(s => s.id !== currentId);
        currentId = null;
        document.getElementById('messages').innerHTML = '';
        document.getElementById('chat-title').textContent = 'Select a session';
        renderSidebar();
    } catch (e) {
        showError('Failed to delete session: ' + e.message);
    }
}

function handleSend() {
    const useStream = document.getElementById('stream-mode').checked;
    if (useStream) {
        sendMessageStream();
    } else {
        sendMessage();
    }
}

document.getElementById('btn-new').onclick = createSession;
document.getElementById('btn-send').onclick = handleSend;
document.getElementById('btn-delete').onclick = deleteSession;
document.getElementById('btn-cancel').onclick = cancelGeneration;
document.getElementById('msg-input').onkeydown = e => {
    if (e.key === 'Enter' && !e.shiftKey) { e.preventDefault(); if (!isGenerating) handleSend(); }
};

loadModels();
loadSessions();