// ============================================================
// Security Lock — Admin Dashboard JS
// ============================================================

let enrollTimer = null;
let enrollPollActive = false;

// --- Tab Navigation ---
document.querySelectorAll('.tab').forEach(btn => {
    btn.addEventListener('click', () => {
        document.querySelectorAll('.tab').forEach(t => t.classList.remove('active'));
        document.querySelectorAll('.panel').forEach(p => p.classList.remove('active'));
        btn.classList.add('active');
        document.getElementById(btn.dataset.tab).classList.add('active');
        const tab = btn.dataset.tab;
        if (tab === 'dashboard') loadStatus();
        if (tab === 'cards') loadCards();
        if (tab === 'rooms') loadRooms();
        if (tab === 'logs') loadLogs();
        if (tab === 'settings') loadSettings();
    });
});

// --- Toast ---
function toast(msg, type) {
    type = type || 'success';
    var el = document.getElementById('toast');
    el.textContent = msg;
    el.className = 'toast ' + type;
    setTimeout(function() { el.classList.add('hidden'); }, 2500);
}

// --- API helpers ---
function api(url, opts) {
    opts = opts || {};
    return fetch(url, opts).then(function(res) {
        return res.json();
    }).catch(function(e) {
        console.error('API error:', url, e);
        return null;
    });
}

function apiPost(url, body) {
    var opts = { method: 'POST' };
    if (body) {
        opts.headers = { 'Content-Type': 'application/json' };
        opts.body = JSON.stringify(body);
    }
    return api(url, opts).then(function(r) {
        if (r && r.ok) toast('Done!');
        else if (r && r.error) toast(r.error, 'error');
        return r;
    });
}

// --- Time formatting ---
function fmtTime(ts) {
    if (!ts || ts < 100000) return ts ? ts + 's' : '—';
    var d = new Date(ts * 1000);
    return d.toLocaleString();
}

function fmtUptime(ms) {
    var s = Math.floor(ms / 1000);
    var m = Math.floor(s / 60);
    var h = Math.floor(m / 60);
    if (h > 0) return h + 'h ' + (m % 60) + 'm';
    if (m > 0) return m + 'm ' + (s % 60) + 's';
    return s + 's';
}

// --- Dashboard ---
function loadStatus() {
    api('/api/status').then(function(d) {
        if (!d) return;
        document.getElementById('dLockStatus').textContent = d.locked ? 'Locked' : 'Unlocked';
        document.getElementById('dBleStatus').textContent = d.ble_connected ? 'Connected' : 'Off';
        document.getElementById('dCardCount').textContent = d.card_count;
        document.getElementById('dRoomCount').textContent = d.room_count;
        document.getElementById('dLogCount').textContent = d.log_count;
        document.getElementById('dUptime').textContent = fmtUptime(d.uptime_ms);

        var badge = document.getElementById('statusBadge');
        badge.textContent = d.locked ? 'Locked' : 'Unlocked';
        badge.className = 'badge ' + (d.locked ? 'locked' : 'unlocked');

        if (d.last_unlock) {
            document.getElementById('dLastUnlock').textContent =
                'Room ' + d.last_unlock.room + ' via ' + d.last_unlock.method + ' at ' + fmtTime(d.last_unlock.ts);
        }
    });
}

// --- Cards ---
function loadCards() {
    api('/api/cards').then(function(cards) {
        if (!cards) return;
        var body = document.getElementById('cardBody');
        body.innerHTML = '';
        cards.forEach(function(c) {
            var tr = document.createElement('tr');
            tr.innerHTML = '<td>' + c.uid + '</td><td>' + c.room + '</td><td>' + fmtTime(c.added) + '</td><td>' + fmtTime(c.last) + '</td>' +
                '<td><button class="btn danger" onclick="deleteCard(\'' + c.uid + '\')">🗑</button></td>';
            body.appendChild(tr);
        });
    });
}

function deleteCard(uid) {
    if (!confirm('Delete card ' + uid + '?')) return;
    api('/api/cards/' + encodeURIComponent(uid), { method: 'DELETE' }).then(function(r) {
        if (r && r.ok) { toast('Card deleted'); loadCards(); }
        else toast('Failed', 'error');
    });
}

function addCardManual() {
    var uid = document.getElementById('manualUID').value.trim();
    var room = document.getElementById('manualRoom').value.trim();
    if (!uid || !room) return toast('Enter UID and room', 'error');
    apiPost('/api/card/add', { uid: uid, room: room }).then(function(r) {
        if (r && r.ok) {
            document.getElementById('manualUID').value = '';
            document.getElementById('manualRoom').value = '';
            loadCards();
        }
    });
}

// --- Enrollment (Modal) ---
function startEnroll() {
    // Show modal in waiting state
    document.getElementById('enrollModal').classList.remove('hidden');
    document.getElementById('enrollWaiting').classList.remove('hidden');
    document.getElementById('enrollSuccess').classList.add('hidden');
    document.getElementById('enrollCountdown').textContent = 'Waiting for card tap...';
    document.getElementById('enrollRoom').value = '';

    // Fire and forget: tell device to start enrollment
    var x = new XMLHttpRequest();
    x.open('GET', '/api/enroll/start', true);
    x.send();

    // Start polling immediately — don't wait for the above
    enrollPollActive = true;
    setTimeout(pollEnrollStatus, 500);
}

function pollEnrollStatus() {
    if (!enrollPollActive) return;

    var x = new XMLHttpRequest();
    x.open('GET', '/api/enroll/status', true);
    x.timeout = 3000;
    x.onload = function() {
        if (x.status !== 200) {
            if (enrollPollActive) setTimeout(pollEnrollStatus, 1000);
            return;
        }
        try {
            var r = JSON.parse(x.responseText);
            console.log('Enroll poll:', x.responseText);

            if (r && r.uid) {
                enrollPollActive = false;
                document.getElementById('enrollWaiting').classList.add('hidden');
                document.getElementById('enrollSuccess').classList.remove('hidden');
                document.getElementById('enrollScannedUID').textContent = r.uid;
                document.getElementById('enrollRoom').focus();
                return;
            }

            if (r && r.expired) {
                enrollPollActive = false;
                document.getElementById('enrollCountdown').textContent = 'Timed out!';
                toast('Enrollment timed out. Try again.', 'error');
                setTimeout(function() { cancelEnroll(); }, 1500);
                return;
            }

            // Still waiting
            if (enrollPollActive) setTimeout(pollEnrollStatus, 800);
        } catch(e) {
            console.error('Enroll parse error:', e);
            if (enrollPollActive) setTimeout(pollEnrollStatus, 1000);
        }
    };
    x.onerror = function() {
        if (enrollPollActive) setTimeout(pollEnrollStatus, 1500);
    };
    x.ontimeout = function() {
        if (enrollPollActive) setTimeout(pollEnrollStatus, 1000);
    };
    x.send();
}

function cancelEnroll() {
    enrollPollActive = false;
    document.getElementById('enrollModal').classList.add('hidden');
    var x = new XMLHttpRequest();
    x.open('GET', '/api/enroll/cancel', true);
    x.send();
}

function saveEnrolled() {
    var room = document.getElementById('enrollRoom').value.trim();
    if (!room) return toast('Enter room number', 'error');
    apiPost('/api/cards/assign', { room: room }).then(function(r) {
        if (r && r.ok) {
            document.getElementById('enrollModal').classList.add('hidden');
            enrollPollActive = false;
            toast('Card saved!');
            loadCards();
        }
    });
}

// --- Rooms ---
function loadRooms() {
    api('/api/rooms').then(function(rooms) {
        if (!rooms) return;
        var body = document.getElementById('roomBody');
        body.innerHTML = '';
        rooms.forEach(function(r) {
            var tr = document.createElement('tr');
            tr.innerHTML = '<td>' + r.room + '</td><td><code>' + r.code + '</code></td>' +
                '<td><button class="btn secondary" onclick="regenCode(\'' + r.room + '\')">🔄</button> ' +
                '<button class="btn danger" onclick="deleteRoom(\'' + r.room + '\')">🗑</button></td>';
            body.appendChild(tr);
        });
    });
}

function addRoom() {
    var room = document.getElementById('newRoom').value.trim();
    if (!room) return toast('Enter room number', 'error');
    apiPost('/api/rooms', { room: room }).then(function(r) {
        if (r && r.ok) {
            document.getElementById('newRoom').value = '';
            loadRooms();
        }
    });
}

function deleteRoom(room) {
    if (!confirm('Delete room ' + room + ' and all its cards?')) return;
    api('/api/rooms/' + room, { method: 'DELETE' }).then(function(r) {
        if (r && r.ok) { toast('Room deleted'); loadRooms(); loadCards(); }
        else toast('Failed', 'error');
    });
}

function regenCode(room) {
    apiPost('/api/rooms/' + room + '/regenerate').then(function(r) {
        if (r && r.ok) loadRooms();
    });
}

// --- Logs ---
function loadLogs() {
    var method = document.getElementById('filterMethod').value;
    var result = document.getElementById('filterResult').value;
    var url = '/api/logs?';
    if (method) url += 'method=' + method + '&';
    if (result) url += 'result=' + result;

    api(url).then(function(logs) {
        if (!logs) return;
        var body = document.getElementById('logBody');
        body.innerHTML = '';
        for (var i = logs.length - 1; i >= 0; i--) {
            var e = logs[i];
            var cls = e.result === 'GRANTED' ? 'res-granted' : e.result === 'DENIED' ? 'res-denied' : e.result === 'LOCKOUT' ? 'res-lockout' : '';
            var tr = document.createElement('tr');
            tr.innerHTML = '<td>' + e.i + '</td><td>' + fmtTime(e.ts) + '</td><td>' + e.room + '</td><td>' + e.method + '</td>' +
                '<td class="' + cls + '">' + e.result + '</td><td>' + e.id + '</td>';
            body.appendChild(tr);
        }
    });
}

function exportLogs() {
    window.open('/api/logs/export', '_blank');
}

function clearLogs() {
    if (!confirm('Clear ALL logs? This cannot be undone.')) return;
    apiPost('/api/logs/clear').then(function() { loadLogs(); });
}

// --- Settings ---
function loadSettings() {
    api('/api/settings').then(function(s) {
        if (!s) return;
        document.getElementById('sSecret').value = s.secret;
        document.getElementById('sUnlockMs').value = s.unlock_ms;
        document.getElementById('sMaxAttempts').value = s.max_attempts;
        document.getElementById('sLockoutMs').value = s.lockout_ms;
        document.getElementById('sAdminPw').value = s.admin_pw;
        document.getElementById('sReplayMs').value = s.replay_ms;
        document.getElementById('sBtnCooldownMs').value = s.btn_cooldown_ms;
        document.getElementById('sAdminTimeoutMs').value = s.admin_timeout_ms;
        document.getElementById('sAdminGraceMs').value = s.admin_grace_ms;
        document.getElementById('sEnrollTimeoutMs').value = s.enroll_timeout_ms;
    });
}

function saveSettings() {
    var body = {
        secret: document.getElementById('sSecret').value,
        unlock_ms: parseInt(document.getElementById('sUnlockMs').value),
        max_attempts: parseInt(document.getElementById('sMaxAttempts').value),
        lockout_ms: parseInt(document.getElementById('sLockoutMs').value),
        admin_pw: document.getElementById('sAdminPw').value,
        replay_ms: parseInt(document.getElementById('sReplayMs').value),
        btn_cooldown_ms: parseInt(document.getElementById('sBtnCooldownMs').value),
        admin_timeout_ms: parseInt(document.getElementById('sAdminTimeoutMs').value),
        admin_grace_ms: parseInt(document.getElementById('sAdminGraceMs').value),
        enroll_timeout_ms: parseInt(document.getElementById('sEnrollTimeoutMs').value)
    };
    apiPost('/api/settings', body);
}

function toggleSecret() {
    var inp = document.getElementById('sSecret');
    inp.type = inp.type === 'password' ? 'text' : 'password';
}

// --- System ---
function downloadBackup() {
    window.open('/api/backup', '_blank');
}

function uploadRestore() {
    var file = document.getElementById('restoreFile').files[0];
    if (!file) return toast('Select a file first', 'error');
    var reader = new FileReader();
    reader.onload = function(e) {
        if (!confirm('Restore backup? Device will restart.')) return;
        try {
            var data = JSON.parse(e.target.result);
            apiPost('/api/restore', data);
        } catch(ex) {
            toast('Invalid JSON file', 'error');
        }
    };
    reader.readAsText(file);
}

function restartDevice() {
    if (!confirm('Restart device?')) return;
    apiPost('/api/restart').then(function() { toast('Restarting...'); });
}

function factoryReset() {
    if (!confirm('⚠️ FACTORY RESET?\n\nThis will erase ALL data permanently!')) return;
    if (!confirm('Are you REALLY sure?')) return;
    apiPost('/api/factory-reset').then(function() { toast('Factory reset. Restarting...'); });
}

// --- Init ---
loadStatus();
setInterval(loadStatus, 5000);
