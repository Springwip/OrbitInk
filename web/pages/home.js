function renderStatus(data) {
      document.getElementById('device-model').textContent = data.device || 'N/A';
      document.getElementById('version').textContent = data.version || 'N/A';
      document.getElementById('serial').textContent = data.serial || 'N/A';
      document.getElementById('wifi-status').textContent = data.mode === 'AP'
        ? 'Device hotspot'
        : 'Connected' + (data.rssi ? ' (' + data.rssi + ' dBm)' : '');
      document.getElementById('ip-address').textContent = data.ip || 'N/A';
      document.getElementById('free-heap').textContent = Number.isFinite(data.freeHeap)
        ? data.freeHeap.toLocaleString() + ' bytes'
        : 'N/A';
    }

    portalStatus.then(renderStatus, error => {
      document.getElementById('device-model').textContent = 'Unavailable';
      console.error('Error fetching status:', error);
    });

    function diagnosticsRow(label, value) {
      const row = document.createElement('div');
      row.className = 'info-row';
      const name = document.createElement('span');
      name.className = 'label';
      name.textContent = label;
      const text = document.createElement('span');
      text.className = 'value';
      text.textContent = value;
      row.append(name, text);
      return row;
    }

    // Sync log words (lib/SyncLog) as the device's Sync History screen shows them.
    const SYNC_ROUTES = [
      ['GET', '/api/v1/progress/changes', 'Progress from server'],
      [null, '/api/v1/progress/batch', 'Progress to server'],
      ['GET', '/syncs/progress/:document', 'Book progress from server'],
      [null, '/syncs/progress', 'Book progress to server'],
      [null, '/users/auth', 'Sign-in'],
      [null, '/users/create', 'Account creation'],
      [null, '/api/v1/clippings', 'Clippings'],
      [null, '/api/v1/clippings/:document', 'Clippings'],
      ['STATS', 'sync', 'Reading statistics'],
    ];
    const SYNC_RESULTS = {
      'ok': 'OK', 'complete': 'OK', 'connection-failed': 'no connection', 'authentication-failed': 'sign-in rejected',
      'unsupported': 'not supported by the server', 'low-memory': 'not enough memory', 'skipped': 'skipped',
      'server-error': 'server error', 'no-remote-progress': 'nothing on the server', 'storage-error': 'SD card error',
      'no-credentials': 'no account', 'incomplete': 'interrupted', 'sync-stopped': 'interrupted',
    };

    function syncRouteLabel(entry) {
      for (const [method, route, label] of SYNC_ROUTES) {
        if (entry.route === route && (!method || entry.method === method)) return label;
      }
      if (entry.route.startsWith('/api/v1/stats/')) return 'Reading statistics';
      return 'Sync';
    }

    function syncResultLabel(result) {
      if (SYNC_RESULTS[result]) return SYNC_RESULTS[result];
      if (result.endsWith('-incomplete')) return 'interrupted';
      return 'invalid reply';
    }

    function syncSucceeded(result) {
      return result === 'ok' || result === 'complete' || result === 'skipped' || result === 'no-remote-progress';
    }

    // The device clock is UTC; the browser shows its own local time.
    function syncTime(utc) {
      if (!utc) return 'Clock not set';
      const when = new Date(utc * 1000);
      const sameDay = when.toDateString() === new Date().toDateString();
      return sameDay
        ? when.toLocaleTimeString([], { hour: '2-digit', minute: '2-digit' })
        : when.toLocaleDateString([], { day: 'numeric', month: 'short' }) + ' ' +
          when.toLocaleTimeString([], { hour: '2-digit', minute: '2-digit' });
    }

    function icon(name) {
      const i = document.createElement('span');
      i.className = 'ic ic-' + name;
      i.setAttribute('aria-hidden', 'true');
      return i;
    }

    function setSummary(id, value, note) {
      document.getElementById('summary-' + id).textContent = value;
      document.getElementById('summary-' + id + '-note').textContent = note || '';
    }

    function renderSummary(d) {
      // Three segments like the device status bar.
      document.getElementById('summary-battery-icon').className = 'ic ic-battery-' +
        (!d.battery.known || d.battery.percent >= 67 ? 'full' : d.battery.percent >= 34 ? 'medium' : 'low');
      setSummary('battery', d.battery.known ? d.battery.percent + '%' : 'N/A',
        d.battery.known && d.battery.awakeTenthsPerHour >= 0
          ? (d.battery.awakeTenthsPerHour / 10).toFixed(1) + ' %/h while reading'
          : '');
      const books = d.library ? d.library.books : -1;
      setSummary('library', books >= 0 ? books.toLocaleString() + (books === 1 ? ' book' : ' books') : 'N/A',
        books >= 0 ? 'As of the last Library scan' : 'Open the Library on the device once');
      const recent = (d.sync && d.sync.recent) || [];
      const last = recent.find(e => e.utc) || recent[0];
      // The server check runs with each sync: a reader whose sync log is gone (an older
      // firmware logged no BookOrbit request) still shows when it last reached the server.
      const checked = d.sync.server && d.sync.server.checkedUtc >= 1577836800 ? d.sync.server.checkedUtc : 0;
      const lastNote = last ? 'Last sync ' + syncTime(last.utc) : checked ? 'Last sync ' + syncTime(checked) : 'Never synced';
      if (!d.sync.configured) {
        setSummary('bookorbit', 'No account', 'Sign in under Settings, BookOrbit');
      } else if (d.sync.booksWaiting || d.sync.parked) {
        const waiting = d.sync.booksWaiting + d.sync.parked;
        setSummary('bookorbit', waiting + ' waiting', lastNote);
      } else if (last && !syncSucceeded(last.result)) {
        setSummary('bookorbit', 'Last sync failed', syncResultLabel(last.result) + ', ' + syncTime(last.utc));
      } else {
        setSummary('bookorbit', 'Up to date', lastNote);
      }
    }

    function renderActivity(recent) {
      const rows = document.getElementById('activity-rows');
      if (!recent.length) {
        rows.replaceChildren(diagnosticsRow('No sync request recorded yet', ''));
        return;
      }
      rows.replaceChildren(...recent.map(entry => {
        const ok = syncSucceeded(entry.result);
        const label = syncRouteLabel(entry);
        const row = document.createElement('div');
        row.className = 'activity-row';
        const text = document.createElement('div');
        text.className = 'activity-text';
        const title = document.createElement('span');
        title.className = 'activity-title';
        title.textContent = label;
        text.append(title);
        if (!ok) {
          const detail = document.createElement('span');
          detail.className = 'activity-detail';
          detail.textContent = 'Failed: ' + syncResultLabel(entry.result);
          text.append(detail);
        }
        const time = document.createElement('span');
        time.className = 'activity-time';
        time.textContent = syncTime(entry.utc);
        row.append(icon(!ok ? 'error' : label === 'Reading statistics' ? 'stats' : 'sync'), text, time);
        return row;
      }));
    }

    // The overview's figures; the full list is on the Diagnostics page.
    async function fetchOverview() {
      try {
        const response = await fetch('/api/diagnostics');
        if (!response.ok) throw new Error('HTTP ' + response.status);
        const d = await response.json();
        renderSummary(d);
        renderActivity((d.sync && d.sync.recent) || []);
      } catch (error) {
        document.getElementById('activity-rows').replaceChildren(diagnosticsRow('Recent activity', 'Unavailable'));
        console.error('Error fetching diagnostics:', error);
      }
    }

    fetchOverview();
