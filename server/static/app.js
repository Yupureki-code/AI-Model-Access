const API = '/api';
let sessions = [], currentId = null;

async function loadSessions() {
  try {
    const res = await fetch(API + '/sessions');
    sessions = await res.json();
    renderSidebar();
  } catch (e) {
    showError('Failed to load sessions: ' + e.message);
  }
}

function renderSidebar() {
  const list = document.getElementById('session-list');
  list.innerHTML = sessions.map(s =>
    `<div class="session-item${s.id===currentId?' active':''}" onclick="selectSession('${s.id}')">
       ${escapeHtml(s.model_name || 'Untitled')}<br><small>${s.id.substring(0,8)}...</small>
     </div>`).join('');
}

async function createSession() {
  try {
    const res = await fetch(API + '/sessions', {
      method: 'POST', headers: {'Content-Type':'application/json'},
      body: JSON.stringify({model_name:'llama3.2',provider:'OLLAMA',endpoint:'http://localhost:11434'})
    });
    if (!res.ok) throw new Error('Failed to create session');
    const s = await res.json();
    sessions.unshift(s);
    selectSession(s.id);
    renderSidebar();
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
    renderSidebar();
  } catch (e) {
    showError('Failed to load session: ' + e.message);
  }
}

function renderMessages(msgs) {
  const container = document.getElementById('messages');
  container.innerHTML = msgs.map(m =>
    `<div class="message ${m.role}"><div class="bubble">${escapeHtml(m.content)}</div></div>`
  ).join('');
  container.scrollTop = container.scrollHeight;
}

async function sendMessage() {
  const input = document.getElementById('msg-input');
  const content = input.value.trim();
  if (!content || !currentId) return;
  input.value = '';
  appendMessage('user', content);
  try {
    const res = await fetch(API + '/sessions/' + currentId + '/messages', {
      method: 'POST', headers: {'Content-Type':'application/json'},
      body: JSON.stringify({content})
    });
    if (!res.ok) throw new Error('Message send failed');
    const reply = await res.json();
    appendMessage('assistant', reply.content || '(empty)');
  } catch (e) {
    showError('Failed to send message: ' + e.message);
  }
}

function sendMessageStream() {
  const input = document.getElementById('msg-input');
  const content = input.value.trim();
  if (!content || !currentId) return;
  input.value = '';
  appendMessage('user', content);
  const bubble = appendMessage('assistant', '');
  fetch(API + '/sessions/' + currentId + '/messages/stream', {
    method: 'POST', headers: {'Content-Type':'application/json'},
    body: JSON.stringify({content})
  }).then(response => {
    if (!response.ok) throw new Error('Stream request failed');
    const reader = response.body.getReader();
    const decoder = new TextDecoder();
    let buffer = '';
    function read() {
      reader.read().then(({done,value}) => {
        if (done) return;
        buffer += decoder.decode(value, {stream:true});
        const parts = buffer.split('\n\n');
        buffer = parts.pop();
        for (const part of parts) {
          if (part.startsWith('data: ')) {
            const data = part.slice(6);
            if (data === '[DONE]') return;
            try {
              const json = JSON.parse(data);
              bubble.textContent += json.content || '';
            } catch(e) {
              bubble.textContent += data;
            }
            document.getElementById('messages').scrollTop = document.getElementById('messages').scrollHeight;
          }
        }
        read();
      }).catch(() => {
        showError('Stream connection lost');
      });
    }
    read();
  }).catch(e => {
    showError('Failed to start stream: ' + e.message);
  });
}

function appendMessage(role, content) {
  const div = document.createElement('div');
  div.className = 'message ' + role;
  const bubble = document.createElement('div');
  bubble.className = 'bubble';
  bubble.textContent = content;
  div.appendChild(bubble);
  document.getElementById('messages').appendChild(div);
  document.getElementById('messages').scrollTop = document.getElementById('messages').scrollHeight;
  return bubble;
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

document.getElementById('btn-new').onclick = createSession;
document.getElementById('btn-send').onclick = sendMessageStream;
document.getElementById('btn-delete').onclick = deleteSession;
document.getElementById('msg-input').onkeydown = e => {
  if (e.key === 'Enter' && !e.shiftKey) { e.preventDefault(); sendMessageStream(); }
};

loadSessions();
