async function fetchStatus() {
      try {
        const response = await fetch('/api/status');
        if (!response.ok) {
          throw new Error('Failed to fetch status: ' + response.status + ' ' + response.statusText);
        }
        const data = await response.json();
        document.getElementById('version').textContent = data.version || 'N/A';
        document.getElementById('serial').textContent = data.serial || 'N/A';
        document.getElementById('ip-address').textContent = data.ip || 'N/A';
        document.getElementById('free-heap').textContent = Number.isFinite(data.freeHeap)
          ? data.freeHeap.toLocaleString() + ' bytes'
          : 'N/A';
      } catch (error) {
        console.error('Error fetching status:', error);
      }
    }

    // Fetch status on page load
    fetchStatus();

    function batteryUse(b) {
      const rate = (tenths, unit) => (tenths / 10).toFixed(1) + ' %/' + unit;
      const parts = [];
      if (b.awakeTenthsPerHour >= 0) parts.push('awake ' + rate(b.awakeTenthsPerHour, 'h'));
      if (b.sleepTenthsPerDay >= 0) parts.push('asleep ' + rate(b.sleepTenthsPerDay, 'day'));
      return parts.length ? parts.join(', ') : 'Not enough data yet (needs the SD journal)';
    }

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

    function serverCompatibility(server) {
      if (!server) return 'N/A';
      const version = server.version || '?';
      switch (server.compatibility) {
        case 'compatible': return version + ', compatible';
        case 'partial': return version + ', older than 3.5 (partial)';
        case 'no_version_route': return 'No version info (server too old?)';
        default: return 'Not checked yet (next sync)';
      }
    }

    function kib(bytes) {
      return Number.isFinite(bytes) ? Math.round(bytes / 1024).toLocaleString() + ' KiB' : 'N/A';
    }

    async function fetchDiagnostics() {
      const rows = document.getElementById('diagnostics-rows');
      try {
        const response = await fetch('/api/diagnostics');
        if (!response.ok) throw new Error('HTTP ' + response.status);
        const d = await response.json();
        rows.replaceChildren(
          diagnosticsRow('SD journal', d.journal.enabled
            ? 'On, ' + kib(d.journal.writtenBytes) + ' written' + (d.journal.droppedLines ? ', ' + d.journal.droppedLines + ' lines dropped' : '')
            : 'Off'),
          diagnosticsRow('Internal RAM free / largest', kib(d.memory.internalFree) + ' / ' + kib(d.memory.internalLargest)),
          diagnosticsRow('PSRAM free / largest', d.memory.psramTotal ? kib(d.memory.psramFree) + ' / ' + kib(d.memory.psramLargest) : 'None'),
          diagnosticsRow('Firmware image / slot', d.firmware.imageBytes ? kib(d.firmware.imageBytes) + ' / ' + kib(d.firmware.slotBytes) + ' (' + d.firmware.slot + ')' : 'N/A'),
          diagnosticsRow('VCOM', d.vcom),
          diagnosticsRow('Battery', d.battery.known ? d.battery.percent + '%' + (d.battery.millivolts ? ', ' + d.battery.millivolts + ' mV' : '') : 'N/A'),
          diagnosticsRow('Battery use', batteryUse(d.battery)),
          diagnosticsRow('BookOrbit sync', d.sync.configured
            ? d.sync.booksWaiting + ' book(s) waiting, ' + d.sync.parked + ' position(s) parked'
            : 'No account'),
          diagnosticsRow('BookOrbit server', serverCompatibility(d.sync.server)),
          diagnosticsRow('Last start', d.start.reset + (d.start.wake ? ', wake ' + d.start.wake : '')),
          diagnosticsRow('Last benchmark', d.lastBenchmark || 'None')
        );
        document.getElementById('diag-journal-link').hidden = !d.files.journal;
        document.getElementById('diag-report-link').hidden = !d.files.report;
      } catch (error) {
        rows.replaceChildren(diagnosticsRow('Diagnostics', 'Unavailable'));
        console.error('Error fetching diagnostics:', error);
      }
    }

    async function generateDiagnosticsReport() {
      const button = document.getElementById('diag-report-btn');
      button.disabled = true;
      try {
        const response = await fetch('/api/diagnostics/report', { method: 'POST' });
        if (!response.ok) throw new Error('HTTP ' + response.status);
        await fetchDiagnostics();
        window.location.href = document.getElementById('diag-report-link').href;
      } catch (error) {
        console.error('Error generating the report:', error);
        alert('The report could not be generated. Check the SD card.');
      } finally {
        button.disabled = false;
      }
    }

    fetchDiagnostics();
