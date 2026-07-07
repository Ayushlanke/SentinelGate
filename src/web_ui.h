#ifndef WEB_UI_H
#define WEB_UI_H

#include <pgmspace.h>

const char INDEX_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Security Lock — Admin</title>
    <link rel="stylesheet" href="/style.css">
</head>
<body>
    <header>
        <h1>🔒 Security Lock</h1>
        <span id="statusBadge" class="badge">Locked</span>
    </header>

    <nav>
        <button class="tab active" data-tab="dashboard">Dashboard</button>
        <button class="tab" data-tab="cards">Cards</button>
        <button class="tab" data-tab="rooms">Rooms</button>
        <button class="tab" data-tab="logs">Logs</button>
        <button class="tab" data-tab="settings">Settings</button>
        <button class="tab" data-tab="system">System</button>
    </nav>

    <!-- DASHBOARD -->
    <section id="dashboard" class="panel active">
        <div class="grid">
            <div class="card">
                <div class="card-icon">🔐</div>
                <div class="card-label">Status</div>
                <div class="card-value" id="dLockStatus">—</div>
            </div>
            <div class="card">
                <div class="card-icon">📱</div>
                <div class="card-label">BLE</div>
                <div class="card-value" id="dBleStatus">—</div>
            </div>
            <div class="card">
                <div class="card-icon">💳</div>
                <div class="card-label">Cards</div>
                <div class="card-value" id="dCardCount">—</div>
            </div>
            <div class="card">
                <div class="card-icon">🏠</div>
                <div class="card-label">Rooms</div>
                <div class="card-value" id="dRoomCount">—</div>
            </div>
            <div class="card">
                <div class="card-icon">📋</div>
                <div class="card-label">Logs</div>
                <div class="card-value" id="dLogCount">—</div>
            </div>
            <div class="card">
                <div class="card-icon">⏱️</div>
                <div class="card-label">Uptime</div>
                <div class="card-value" id="dUptime">—</div>
            </div>
        </div>
        <div class="card wide">
            <div class="card-label">Last Unlock</div>
            <div class="card-value" id="dLastUnlock">None</div>
        </div>
        <div class="actions">
            <button class="btn primary" onclick="apiPost('/api/unlock')">🔓 Unlock</button>
            <button class="btn danger" onclick="apiPost('/api/lock')">🔒 Lock</button>
        </div>
    </section>

    <!-- CARDS -->
    <section id="cards" class="panel">
        <div class="section-header">
            <h2>NFC Cards</h2>
            <button class="btn primary" onclick="startEnroll()">+ Enroll Card</button>
        </div>
        <div class="section-header" style="margin-top:1rem">
            <h3>Add Card Manually</h3>
        </div>
        <div class="inline-form">
            <input type="text" id="manualUID" placeholder="Card UID">
            <input type="text" id="manualRoom" placeholder="Room">
            <button class="btn primary" onclick="addCardManual()">Add</button>
        </div>
        <table id="cardTable">
            <thead><tr><th>UID</th><th>Room</th><th>Added</th><th>Last Used</th><th>Actions</th></tr></thead>
            <tbody id="cardBody"></tbody>
        </table>
    </section>

    <!-- ROOMS -->
    <section id="rooms" class="panel">
        <div class="section-header">
            <h2>Rooms</h2>
        </div>
        <div class="inline-form">
            <input type="text" id="newRoom" placeholder="Room Number">
            <button class="btn primary" onclick="addRoom()">Add Room</button>
        </div>
        <table id="roomTable">
            <thead><tr><th>Room</th><th>Join Code</th><th>Actions</th></tr></thead>
            <tbody id="roomBody"></tbody>
        </table>
    </section>

    <!-- LOGS -->
    <section id="logs" class="panel">
        <div class="section-header">
            <h2>Access Logs</h2>
            <div>
                <button class="btn secondary" onclick="exportLogs()">📥 Export CSV</button>
                <button class="btn danger" onclick="clearLogs()">🗑 Clear</button>
            </div>
        </div>
        <div class="filters">
            <select id="filterMethod" onchange="loadLogs()">
                <option value="">All Methods</option>
                <option value="RFID">RFID</option>
                <option value="BLE">BLE</option>
                <option value="ADMIN">ADMIN</option>
                <option value="BUTTON">BUTTON</option>
            </select>
            <select id="filterResult" onchange="loadLogs()">
                <option value="">All Results</option>
                <option value="GRANTED">Granted</option>
                <option value="DENIED">Denied</option>
                <option value="LOCKOUT">Lockout</option>
                <option value="ENROLLED">Enrolled</option>
            </select>
        </div>
        <table id="logTable">
            <thead><tr><th>#</th><th>Time</th><th>Room</th><th>Method</th><th>Result</th><th>ID</th></tr></thead>
            <tbody id="logBody"></tbody>
        </table>
    </section>

    <!-- SETTINGS -->
    <section id="settings" class="panel">
        <h2>Settings</h2>
        <p class="hint">All values are saved to device memory and persist across reboots.</p>
        <div class="settings-grid">
            <div class="setting">
                <label>BLE Shared Secret</label>
                <div class="secret-row">
                    <input type="password" id="sSecret">
                    <button class="btn-icon" onclick="toggleSecret()">👁</button>
                </div>
            </div>
            <div class="setting">
                <label>Unlock Duration (ms)</label>
                <input type="number" id="sUnlockMs">
            </div>
            <div class="setting">
                <label>Max Wrong Attempts</label>
                <input type="number" id="sMaxAttempts">
            </div>
            <div class="setting">
                <label>Lockout Duration (ms)</label>
                <input type="number" id="sLockoutMs">
            </div>
            <div class="setting">
                <label>Replay Window (ms)</label>
                <input type="number" id="sReplayMs">
            </div>
            <div class="setting">
                <label>Button Cooldown (ms)</label>
                <input type="number" id="sBtnCooldownMs">
            </div>
            <div class="setting">
                <label>Admin Mode Timeout (ms)</label>
                <input type="number" id="sAdminTimeoutMs">
            </div>
            <div class="setting">
                <label>Admin Client Grace (ms)</label>
                <input type="number" id="sAdminGraceMs">
            </div>
            <div class="setting">
                <label>Enrollment Timeout (ms)</label>
                <input type="number" id="sEnrollTimeoutMs">
            </div>
            <div class="setting">
                <label>Admin WiFi Password</label>
                <input type="text" id="sAdminPw">
            </div>
        </div>
        <button class="btn primary" onclick="saveSettings()">💾 Save All Settings</button>
    </section>

    <!-- SYSTEM -->
    <section id="system" class="panel">
        <h2>System</h2>
        <div class="system-grid">
            <div class="sys-card">
                <h3>Backup</h3>
                <p>Download all settings, cards, rooms as JSON.</p>
                <button class="btn primary" onclick="downloadBackup()">📥 Download Backup</button>
            </div>
            <div class="sys-card">
                <h3>Restore</h3>
                <p>Upload a backup JSON file to restore.</p>
                <input type="file" id="restoreFile" accept=".json">
                <button class="btn primary" onclick="uploadRestore()">📤 Restore</button>
            </div>
            <div class="sys-card">
                <h3>Restart</h3>
                <p>Reboot the device. Admin mode will close.</p>
                <button class="btn warning" onclick="restartDevice()">🔄 Restart</button>
            </div>
            <div class="sys-card danger-zone">
                <h3>⚠️ Factory Reset</h3>
                <p>Erase ALL data: cards, rooms, settings, logs.</p>
                <button class="btn danger" onclick="factoryReset()">🗑 Factory Reset</button>
            </div>
        </div>
    </section>

    <!-- ENROLLMENT MODAL -->
    <div id="enrollModal" class="modal hidden">
        <div class="modal-overlay" onclick="cancelEnroll()"></div>
        <div class="modal-box">
            <div id="enrollWaiting">
                <div class="modal-icon">💳</div>
                <h3>Tap Card on Reader</h3>
                <p id="enrollCountdown">Waiting...</p>
                <div class="modal-actions">
                    <button class="btn secondary" onclick="cancelEnroll()">Cancel</button>
                </div>
            </div>
            <div id="enrollSuccess" class="hidden">
                <div class="modal-icon">✅</div>
                <h3 id="enrollScannedUID">—</h3>
                <p>Card scanned! Enter room number:</p>
                <input type="text" id="enrollRoom" placeholder="Room Number (e.g. 101)" autofocus>
                <div class="modal-actions">
                    <button class="btn secondary" onclick="cancelEnroll()">Cancel</button>
                    <button class="btn primary" onclick="saveEnrolled()">Save Card</button>
                </div>
            </div>
        </div>
    </div>

    <div id="toast" class="toast hidden"></div>

    <script src="/app.js"></script>
</body>
</html>
)rawliteral";

const char STYLE_CSS[] PROGMEM = R"rawliteral(* { margin: 0; padding: 0; box-sizing: border-box; }

:root {
    --bg: #0f1117;
    --surface: #1a1d27;
    --surface2: #242836;
    --border: #2e3347;
    --text: #e4e6f0;
    --text2: #8b8fa3;
    --accent: #4f8cff;
    --accent2: #3a6fd8;
    --green: #34d399;
    --red: #ef4444;
    --orange: #f59e0b;
    --radius: 10px;
}

body {
    font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, sans-serif;
    background: var(--bg);
    color: var(--text);
    min-height: 100vh;
    padding-bottom: 2rem;
}

header {
    display: flex;
    align-items: center;
    justify-content: space-between;
    padding: 1rem 1.2rem;
    background: var(--surface);
    border-bottom: 1px solid var(--border);
}

header h1 { font-size: 1.2rem; font-weight: 700; }

.badge {
    padding: 4px 12px;
    border-radius: 20px;
    font-size: 0.75rem;
    font-weight: 600;
    text-transform: uppercase;
}
.badge.locked { background: var(--red); color: #fff; }
.badge.unlocked { background: var(--green); color: #000; }

nav {
    display: flex;
    gap: 0;
    overflow-x: auto;
    background: var(--surface);
    border-bottom: 1px solid var(--border);
    -webkit-overflow-scrolling: touch;
}

.tab {
    flex: 1;
    min-width: max-content;
    padding: 0.7rem 0.8rem;
    background: none;
    border: none;
    color: var(--text2);
    font-size: 0.8rem;
    font-weight: 500;
    cursor: pointer;
    border-bottom: 2px solid transparent;
    transition: all 0.2s;
    white-space: nowrap;
}
.tab:hover { color: var(--text); }
.tab.active { color: var(--accent); border-bottom-color: var(--accent); }

.panel { display: none; padding: 1rem 1.2rem; }
.panel.active { display: block; }

/* Cards grid */
.grid {
    display: grid;
    grid-template-columns: repeat(auto-fill, minmax(140px, 1fr));
    gap: 0.8rem;
    margin-bottom: 1rem;
}

.card {
    background: var(--surface);
    border: 1px solid var(--border);
    border-radius: var(--radius);
    padding: 1rem;
    text-align: center;
    transition: transform 0.15s;
}
.card:hover { transform: translateY(-2px); }
.card.wide { grid-column: 1 / -1; }
.card-icon { font-size: 1.5rem; margin-bottom: 0.3rem; }
.card-label { font-size: 0.7rem; color: var(--text2); text-transform: uppercase; letter-spacing: 0.5px; }
.card-value { font-size: 1.1rem; font-weight: 700; margin-top: 0.2rem; }

/* Buttons */
.btn {
    padding: 0.5rem 1rem;
    border: none;
    border-radius: 6px;
    font-size: 0.85rem;
    font-weight: 600;
    cursor: pointer;
    transition: all 0.15s;
}
.btn.primary { background: var(--accent); color: #fff; }
.btn.primary:hover { background: var(--accent2); }
.btn.secondary { background: var(--surface2); color: var(--text); border: 1px solid var(--border); }
.btn.danger { background: var(--red); color: #fff; }
.btn.danger:hover { opacity: 0.85; }
.btn.warning { background: var(--orange); color: #000; }
.btn-icon { background: none; border: none; cursor: pointer; font-size: 1.1rem; padding: 4px; }

.actions { display: flex; gap: 0.5rem; margin-top: 1rem; }

/* Tables */
table {
    width: 100%;
    border-collapse: collapse;
    margin-top: 0.8rem;
    font-size: 0.8rem;
}
thead { background: var(--surface2); }
th, td { padding: 0.6rem 0.5rem; text-align: left; border-bottom: 1px solid var(--border); }
th { color: var(--text2); font-weight: 600; text-transform: uppercase; font-size: 0.7rem; letter-spacing: 0.5px; }
tr:hover { background: var(--surface); }

/* Forms */
input, select {
    padding: 0.5rem 0.7rem;
    background: var(--surface2);
    border: 1px solid var(--border);
    border-radius: 6px;
    color: var(--text);
    font-size: 0.85rem;
    outline: none;
    transition: border 0.15s;
}
input:focus, select:focus { border-color: var(--accent); }

.inline-form {
    display: flex;
    gap: 0.5rem;
    flex-wrap: wrap;
    margin-bottom: 0.5rem;
}
.inline-form input { flex: 1; min-width: 100px; }

.section-header {
    display: flex;
    justify-content: space-between;
    align-items: center;
    margin-bottom: 0.8rem;
    flex-wrap: wrap;
    gap: 0.5rem;
}
.section-header h2 { font-size: 1.1rem; }
.section-header h3 { font-size: 0.9rem; color: var(--text2); }

/* Enrollment box */
.enroll-box {
    background: var(--surface);
    border: 1px solid var(--accent);
    border-radius: var(--radius);
    padding: 1rem;
    margin-bottom: 1rem;
}
.enroll-box p { margin-bottom: 0.5rem; color: var(--accent); font-weight: 500; }
.enroll-box .inline-form { margin-bottom: 0.5rem; }

/* Settings */
.settings-grid {
    display: grid;
    grid-template-columns: repeat(auto-fill, minmax(280px, 1fr));
    gap: 1rem;
    margin-bottom: 1rem;
}
.setting {
    background: var(--surface);
    border: 1px solid var(--border);
    border-radius: var(--radius);
    padding: 0.8rem;
}
.setting label {
    display: block;
    font-size: 0.75rem;
    color: var(--text2);
    text-transform: uppercase;
    letter-spacing: 0.5px;
    margin-bottom: 0.4rem;
}
.setting input { width: 100%; }
.secret-row { display: flex; gap: 0.3rem; }
.secret-row input { flex: 1; }

.hint { color: var(--text2); font-size: 0.8rem; margin-bottom: 1rem; }

/* System */
.system-grid {
    display: grid;
    grid-template-columns: repeat(auto-fill, minmax(260px, 1fr));
    gap: 1rem;
}
.sys-card {
    background: var(--surface);
    border: 1px solid var(--border);
    border-radius: var(--radius);
    padding: 1rem;
}
.sys-card h3 { font-size: 0.95rem; margin-bottom: 0.4rem; }
.sys-card p { font-size: 0.8rem; color: var(--text2); margin-bottom: 0.8rem; }
.sys-card input[type="file"] {
    display: block;
    margin-bottom: 0.5rem;
    font-size: 0.8rem;
}
.danger-zone { border-color: var(--red); }

/* Filters */
.filters { display: flex; gap: 0.5rem; margin-bottom: 0.5rem; flex-wrap: wrap; }
.filters select { min-width: 120px; }

/* Modal */
.modal {
    position: fixed;
    top: 0; left: 0; right: 0; bottom: 0;
    z-index: 1000;
    display: flex;
    align-items: center;
    justify-content: center;
}
.modal-overlay {
    position: absolute;
    top: 0; left: 0; right: 0; bottom: 0;
    background: rgba(0,0,0,0.7);
}
.modal-box {
    position: relative;
    background: var(--surface);
    border: 1px solid var(--border);
    border-radius: 14px;
    padding: 2rem 1.5rem;
    width: 90%;
    max-width: 360px;
    text-align: center;
    animation: modalIn 0.2s ease;
}
@keyframes modalIn {
    from { transform: scale(0.9); opacity: 0; }
    to { transform: scale(1); opacity: 1; }
}
.modal-icon { font-size: 2.5rem; margin-bottom: 0.8rem; }
.modal-box h3 {
    font-size: 1.1rem;
    margin-bottom: 0.5rem;
    word-break: break-all;
}
.modal-box p {
    font-size: 0.85rem;
    color: var(--text2);
    margin-bottom: 1rem;
}
.modal-box input {
    width: 100%;
    margin-bottom: 1rem;
    padding: 0.7rem;
    font-size: 1rem;
    text-align: center;
}
.modal-actions {
    display: flex;
    gap: 0.5rem;
    justify-content: center;
}
.modal-actions .btn { min-width: 100px; }

/* Toast */
.toast {
    position: fixed;
    bottom: 1.5rem;
    left: 50%;
    transform: translateX(-50%);
    background: var(--surface2);
    color: var(--text);
    padding: 0.7rem 1.2rem;
    border-radius: 8px;
    font-size: 0.85rem;
    font-weight: 500;
    border: 1px solid var(--border);
    z-index: 1999;
    transition: opacity 0.3s;
}
.toast.hidden { opacity: 0; pointer-events: none; }
.toast.success { border-color: var(--green); }
.toast.error { border-color: var(--red); }

.hidden { display: none !important; }

/* Result badges in tables */
.res-granted { color: var(--green); font-weight: 600; }
.res-denied { color: var(--red); font-weight: 600; }
.res-lockout { color: var(--orange); font-weight: 600; }

/* Responsive */
@media (max-width: 500px) {
    .grid { grid-template-columns: repeat(2, 1fr); }
    .settings-grid { grid-template-columns: 1fr; }
    .system-grid { grid-template-columns: 1fr; }
    header h1 { font-size: 1rem; }
}
)rawliteral";

const char APP_JS[] PROGMEM = R"rawliteral(// ============================================================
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

// --- Fmt Uptime ---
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
    document.getElementById('enrollModal').classList.remove('hidden');
    document.getElementById('enrollWaiting').classList.remove('hidden');
    document.getElementById('enrollSuccess').classList.add('hidden');
    document.getElementById('enrollCountdown').textContent = 'Waiting for card tap...';
    document.getElementById('enrollRoom').value = '';

    var x = new XMLHttpRequest();
    x.open('GET', '/api/enroll/start', true);
    x.send();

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
)rawliteral";

#endif // WEB_UI_H
