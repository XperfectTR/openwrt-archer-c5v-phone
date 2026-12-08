'use strict';
'require view';
'require form';
'require fs';
'require rpc';
'require poll';

var callServiceList = rpc.declare({
	object: 'service',
	method: 'list',
	params: [ 'name' ],
	expect: { '': {} }
});

function lastMatch(lines, re) {
	for (var i = lines.length - 1; i >= 0; i--)
		if (re.test(lines[i]))
			return lines[i];
	return null;
}

function getStatus() {
	return Promise.all([
		L.resolveDefault(fs.read('/sys/devices/platform/c5v-fxs/status'), ''),
		L.resolveDefault(fs.read('/sys/devices/platform/c5v-fxs/line0_hook'), ''),
		L.resolveDefault(callServiceList('c5v-phone'), {}),
		L.resolveDefault(fs.exec('/sbin/logread', [ '-e', 'baresip' ]), {})
	]).then(function(r) {
		var running = false;
		try { running = Object.keys(r[2]['c5v-phone'].instances).length > 0; } catch (e) {}
		var log = ((r[3] && r[3].stdout) || '').split('\n');
		var reg = lastMatch(log, /\{.*\} (\d{3} .*)|reg: |registered|REGISTER|register/i);
		var call = lastMatch(log, /c5vfxs: (dialing|incoming|call closed|off-hook|on-hook)/);
		return {
			hw: (r[0] || '').trim() || _('driver not loaded'),
			hook: (r[1] || '').trim() === '1' ? _('off-hook') : _('on-hook'),
			running: running,
			reg: reg ? reg.replace(/^.*baresip\[\d+\]: /, '') : '-',
			call: call ? call.replace(/^.*baresip\[\d+\]: c5vfxs: /, '') : '-'
		};
	});
}

function renderStatus(st) {
	var rows = [
		[ _('Phone port (SLIC)'), st.hw ],
		[ _('Handset'), st.hook ],
		[ _('SIP service'), st.running ? _('running') : _('stopped') ],
		[ _('Last SIP registration message'), st.reg ],
		[ _('Last phone event'), st.call ]
	];
	return E('table', { 'class': 'table' }, rows.map(function(r) {
		return E('tr', { 'class': 'tr' }, [
			E('td', { 'class': 'td left', 'width': '33%' }, r[0]),
			E('td', { 'class': 'td left' }, r[1])
		]);
	}));
}

return view.extend({
	load: function() {
		return getStatus();
	},

	render: function(st) {
		var m, s, o;

		m = new form.Map('c5v-phone', _('Analog phone (SIP)'),
			_('Connect a regular analog telephone to the PHONE port and register it to your SIP provider. Lift the handset for dial tone, dial the number and wait 4 seconds or press # to call. Incoming calls ring the phone.'));

		s = m.section(form.NamedSection, 'main', 'phone', _('Status'));
		s.render = function() {
			var box = E('div', { 'id': 'c5v-phone-status' }, renderStatus(st));
			poll.add(function() {
				return getStatus().then(function(n) {
					var el = document.getElementById('c5v-phone-status');
					if (el) el.replaceChildren(renderStatus(n));
				});
			}, 5);
			return E('div', { 'class': 'cbi-section' }, [ E('h3', _('Status')), box ]);
		};

		s = m.section(form.NamedSection, 'main', 'phone', _('Phone'));
		o = s.option(form.Flag, 'enabled', _('Enable'));
		o.rmempty = false;
		o = s.option(form.Value, 'dial_timeout', _('Dial timeout (s)'),
			_('Seconds after the last digit before the call is placed.'));
		o.datatype = 'range(1,15)';
		o.placeholder = '4';
		o = s.option(form.ListValue, 'cid', _('Caller ID'),
			_('Shows the caller\'s number on the phone display. Bell 202 works in Turkey (tested with Gigaset A270); try ETSI if nothing is shown.'));
		o.value('bell', _('Bell 202 FSK'));
		o.value('etsi', _('ETSI FSK (V.23)'));
		o.value('off', _('Off'));
		o.default = 'bell';

		s = m.section(form.NamedSection, 'sip', 'account', _('SIP account'));
		o = s.option(form.Value, 'server', _('SIP server / domain'));
		o.placeholder = 'sip.example.com';
		o.rmempty = false;
		o.validate = function(id, v) {
			v = (v || '').trim();
			return (v === '' || /^[A-Za-z0-9.\-\[\]:]+$/.test(v)) ? true
				: _('Only the server name, e.g. sip.example.com (no sip: prefix or spaces)');
		};
		o.write = function(sid, v) { return form.Value.prototype.write.call(this, sid, (v || '').trim()); };
		o = s.option(form.Value, 'username', _('Username / number'));
		o = s.option(form.Value, 'password', _('Password'));
		o.password = true;
		o = s.option(form.Value, 'auth_user', _('Authentication user'),
			_('Only if your provider uses a different login than the username.'));
		o.optional = true;
		o = s.option(form.Value, 'display_name', _('Display name'));
		o.optional = true;
		o = s.option(form.ListValue, 'transport', _('Transport'));
		o.value('udp', 'UDP');
		o.value('tcp', 'TCP');
		o.value('tls', 'TLS');
		o.default = 'udp';
		o = s.option(form.Value, 'port', _('Port'));
		o.datatype = 'port';
		o.placeholder = '5060';
		o.optional = true;
		o = s.option(form.Value, 'outbound_proxy', _('Outbound proxy'));
		o.optional = true;
		o.placeholder = 'proxy.example.com:5060';

		return m.render();
	}
});
