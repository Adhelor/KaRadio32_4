var content = "Content-type",
	ctype = "application/x-www-form-urlencoded",
	cjson = "application/json";
var auto, intervalid, intervalrssi, timeid, websocket, urlmonitor, e, moniPlaying = false, editPlaying = false, editIndex = 0, curtab = "tab-content1", stchanged = false, maxStation = 255, themeIn = "0";
const karadio = "Karadio32";
const working = "Working.. Please Wait";
// Global elements and state array
let cv, cx;
window.palColors = Array(17).fill("#000000");

function openwebsocket() {
	//	autoplay(); //to force the server socket to accept and open the web server client.
	websocket = new WebSocket("ws://" + window.location.host + "/");
	console.log("url:" + "ws://" + window.location.host + "/");


	websocket.onmessage = function (event) {
		try {
			console.log("onmessage:" + event.data);
			var arr = JSON.parse(event.data);
			if (arr["meta"] == "") { document.getElementById('meta').innerHTML = karadio; setMainHeight(curtab); }
			if (arr["meta"]) {
				document.getElementById('meta').innerHTML = arr["meta"].replace(/\\/g, "");
				setMainHeight(curtab);
			}
			changeTitle(document.getElementById('meta').innerHTML);
			if (arr["wsvol"]) onRangeVolChange(arr['wsvol'], false);
			if (arr["lsleep"]) labelSleep(arr["lsleep"]);
			if (arr["lwake"]) labelWake(arr["lwake"]);
			if (arr["wsicy"]) icyResp(arr["wsicy"]);
			if (arr["wssound"]) soundResp(arr["wssound"]);
			if (arr["monitor"]) playMonitor(arr["monitor"]);
			if (arr["wsstation"]) wsplayStation(arr["wsstation"]);
			if (Object.prototype.hasOwnProperty.call(arr, "wsrssi"))
				document.getElementById('rssi').textContent = arr["wsrssi"] + ' dBm';
			if (arr["upgrade"]) { document.getElementById('updatefb').innerHTML = arr["upgrade"]; }
			if (arr["iurl"]) { document.getElementById('instant_url').value = arr["iurl"]; buildURL(); }
			if (arr["ipath"]) { document.getElementById('instant_path').value = arr["ipath"]; buildURL(); }
			if (arr["iport"]) { document.getElementById('instant_port').value = arr["iport"]; buildURL(); }
		} catch (e) { console.log("error" + e); }
	}

	websocket.onopen = function (event) {
		console.log("Open, url:" + "ws://" + window.location.host + "/");
		if (window.timerID) { /* a setInterval has been fired */
			window.clearInterval(window.timerID);
			window.timerID = 0;
		}
		wsaskrssi();
		if (intervalrssi) window.clearInterval(intervalrssi);
		intervalrssi = window.setInterval(wsaskrssi, 5000);
		websocket.send("opencheck");
	}
	websocket.onclose = function (event) {
		console.log("onclose code: " + event.code);
		console.log("onclose reason: " + event.reason);
		if (!window.timerID) { /* avoid firing a new setInterval, after one has been done */
			window.timerID = setInterval(function () { checkwebsocket() }, 1500);
		}
		if (intervalrssi) {
			window.clearInterval(intervalrssi);
			intervalrssi = 0;
		}
	}
	websocket.onerror = function (event) {
		// handle error event
		console.log("onerror reason: " + event.reason);
		websocket.close();
	}
}

// Change the title of the page
function changeTitle($arr) {
	window.parent.document.title = $arr; // on change l'attribut <title>
}

// ask for the rssi and restart the timer
function wsaskrssi() {
	try {
		if (websocket && websocket.readyState === WebSocket.OPEN)
			websocket.send("wsrssi &");
	} catch (e) { console.log("error" + e); }
}

function wsplayStation($arr) {
	var i;
	select = document.getElementById('stationsSelect');
	opt = select.options;
	for (i = 0; i < maxStation; i++) {
		id = opt[i].value.split(":");
		id = id[0];
		if (id == $arr) break;
	}
	if (i == maxStation) i = 0;
	select.selectedIndex = i;
}

function playMonitor($arr) {
	urlmonitor = "";
	urlmonitor = $arr;
	if (moniPlaying) {
		monitor = document.getElementById("audio");
		if (urlmonitor.endsWith("/"))
			var src = urlmonitor + ";";
		else src = urlmonitor;
		monitor.src = src;
		monitor.play();
	}
}
function mplay() {
	monitor = document.getElementById("audio");
	if (urlmonitor.endsWith("/"))
		var src = urlmonitor + ";";
	else src = urlmonitor;
	monitor.src = src;
	monitor.volume = document.getElementById("volm_range").value / 100;
	while (monitor.networkState == 2);
	monitor.play();
	moniPlaying = true;
	monitor.muted = false;
}

function monerror() {
	monitor = document.getElementById("audio");
	console.log("monitor error1 " + monitor.error.code);
}
function mstop() {
	monitor = document.getElementById("audio");
	monitor.muted = true;
	monitor.src = 'http://karadio.karawin.fr/silence-1sec.mp3';
	moniPlaying = false;
}
function mpause() {
	monitor = document.getElementById("audio");
	monitor.pause();
}
function mvol($val) {
	monitor = document.getElementById("audio");
	monitor.volume = $val;
}

function checkwebsocket() {
	if (typeof websocket == 'undefined') openwebsocket();
	else {
		if (websocket.readyState == websocket.CLOSED) openwebsocket();
		else if (websocket.readyState == websocket.OPEN) websocket.send("opencheck");
	}
}

//check for a valid ip	
function chkip($this) {
	if (/^([0-9]+\.){3}[0-9]+$/.test($this.value)) $this.style.color = "green";
	else $this.style.color = "red";
}

function clickdhcp() {
	if (document.getElementById("dhcp").checked) {
		document.getElementById("ip").setAttribute("disabled", "");
		document.getElementById("mask").setAttribute("disabled", "");
		document.getElementById("gw").setAttribute("disabled", "");
	} else {
		document.getElementById("ip").removeAttribute("disabled");
		document.getElementById("mask").removeAttribute("disabled");
		document.getElementById("gw").removeAttribute("disabled");
	}
}
function clickdhcp2() {
	if (document.getElementById("dhcp2").checked) {
		document.getElementById("ip2").setAttribute("disabled", "");
		document.getElementById("mask2").setAttribute("disabled", "");
		document.getElementById("gw2").setAttribute("disabled", "");
	} else {
		document.getElementById("ip2").removeAttribute("disabled");
		document.getElementById("mask2").removeAttribute("disabled");
		document.getElementById("gw2").removeAttribute("disabled");
	}
}


function valid() {
	wifi(1);
	alert("System reboot. Please change your browser address to the new one.");
}

function validOutput() {
	hardware(1);
	alert("System reboot.");
}

function scrollTo(to, duration) {
	if (duration < 0) return;
	var scrollTop = document.body.scrollTop + document.documentElement.scrollTop;
	var difference = to - scrollTop;
	var perTick = difference / duration * 10;

	setTimeout(function () {
		scrollTop = scrollTop + perTick;
		document.body.scrollTop = scrollTop;
		document.documentElement.scrollTop = scrollTop;
		if (scrollTop === to) return;
		scrollTo(to, duration - 10);
	}, 10);
}

// go to top
function wtop() {
	//	window.scrollTo(0, 0);
	scrollTo(0, 200);
}

// display current time
function dtime() {
	var d = new Date(), elt = document.getElementById('sminutes'), eltw = document.getElementById('wminutes');
	//	document.getElementById("time").innerHTML = d.toLocaleTimeString();	
	udate = d.toTimeString().split(" ");
	document.getElementById("time").innerHTML = udate[0];
	if ((!isNaN(elt.innerHTML)) && (elt.innerHTML != "0"))
		--elt.innerHTML;
	if ((!isNaN(elt.innerHTML)) && (elt.innerHTML == 0)) elt.innerHTML = "0";
	if ((!isNaN(eltw.innerHTML)) && (eltw.innerHTML != "0"))
		--eltw.innerHTML;
	if ((!isNaN(eltw.innerHTML)) && (eltw.innerHTML == 0)) eltw.innerHTML = "0";
}
// return the timezone (+/-x)
function timezone(offset) {
	var minutes = Math.abs(offset);
	var hours = Math.floor(minutes / 60);
	minutes = Math.abs(offset % 60);
	var prefix = offset < 0 ? "+" : "-";
	//	document.getElementById('atzo').innerHTML = prefix+hours+":"+minutes;	
	return prefix + hours + ":" + minutes;
}

function labelSleep(label) {
	document.getElementById('sminutes').innerHTML = label;
}
function sleepup(e) {
	if (e.keyCode == 13) startSleep();
}
function startSleep() {
	var valm, h0, h1;
	var cur = new Date();
	var hop = document.getElementById("sleepdelay").value.split(":");
	h0 = parseInt(hop[0], 10);
	h1 = parseInt(hop[1], 10);
	if (!isNaN(h0)) {
		if (!isNaN(h1)) // time mode
		{
			fut = new Date(cur.getFullYear(), cur.getMonth(), cur.getDate(), h0, h1, 0);
			if (fut.getTime() > cur.getTime())
				valm = Math.round((fut.getTime() - cur.getTime()) / 60000); //seconds
			else valm = 1440 - Math.round((cur.getTime() - fut.getTime()) / 60000); //seconds
			if (valm == 0)
				if (fut.getTime() > cur.getTime()) valm = 1; // 1 minute mini
				else valm = 1440;
		} else valm = h0; // minute mode
		websocket.send("startSleep=" + valm + "&");
		//		labelSleep("Started, Good night!");
		//		window.setTimeout(labelSleep, 2000 ,(valm*60)-2);	
	} else {
		labelSleep("Error, try again");
		window.setTimeout(labelSleep, 2000, "0");
	}
}

function stopSleep() {
	var a = document.getElementById("sleepdelay").value;
	websocket.send("stopSleep");
	labelSleep("0");
	//    window.setTimeout(labelSleep, 2000, a);	
}

function labelWake(label) {
	document.getElementById('wminutes').innerHTML = label;
}
function wakeup(e) {
	if (e.keyCode == 13) startWake();
}
function startWake() {
	var valm, h0, h1;
	var cur = new Date();
	var hop = document.getElementById("wakedelay").value.split(":");
	h0 = parseInt(hop[0], 10);
	h1 = parseInt(hop[1], 10);
	if (!isNaN(h0)) {
		if (!isNaN(h1)) // time mode
		{
			fut = new Date(cur.getFullYear(), cur.getMonth(), cur.getDate(), h0, h1, 0);
			if (fut.getTime() > cur.getTime())
				valm = Math.round((fut.getTime() - cur.getTime()) / 60000); //seconds
			else valm = 1440 - Math.round((cur.getTime() - fut.getTime()) / 60000); //seconds
			if (valm == 0)
				if (fut.getTime() > cur.getTime()) valm = 1; // 1 minute mini
				else valm = 1440;
		} else valm = h0; // minute mode
		websocket.send("startWake=" + valm + "&");
		//		labelWake("Started");
		//		window.setTimeout(labelWake, 2000 ,(valm*60)-2);	
	} else {
		labelWake("Error, try again");
		window.setTimeout(labelWake, 2000, "0");
	}
}

function stopWake() {
	var a = document.getElementById("wakedelay").value;
	websocket.send("stopWake");
	labelWake("0");
}



function promptworking(label) {
	document.getElementById('meta').innerHTML = label;
	if (label == "") {
		document.getElementById('meta').innerHTML = karadio;
		//		refresh();
	}
}

function saveTextAsFile() {
	var output = '', id, textFileAsBlob, downloadLink, fileName;
	//	for (var key in localStorage) {
	for (id = 0; id < maxStation; id++) {
		//	output = output+(localStorage[key])+'\n';
		output = output + (localStorage[id]) + '\n';
	}
	fileName = document.getElementById('filesave').value;
	if (fileName == "")
		alert("Please give a file name");
	else {
		textFileAsBlob = new Blob([output], { type: 'text/plain' }),
			downloadLink = document.createElement("a");
		downloadLink.style.display = "none";
		downloadLink.setAttribute("download", fileName);
		document.body.appendChild(downloadLink);

		if (window.navigator.msSaveOrOpenBlob)
			downloadLink.addEventListener("click", function () {
				window.navigator.msSaveBlob(textFileAsBlob, fileName);
			});
		else if ('URL' in window)
			downloadLink.href = window.URL.createObjectURL(textFileAsBlob);
		else
			downloadLink.href = window.webkitURL.createObjectURL(textFileAsBlob);
		downloadLink.click();
	}
}

function full() {
	if (document.getElementById('Full').checked) {
		if ((document.getElementById('not1').innerHTML == "") && (document.getElementById('not1').innerHTML == ""))
			document.getElementById('lnot1').style.display = "none";
		else document.getElementById('lnot1').style.display = "inline-block";

		if (document.getElementById('bitr').innerHTML == "")
			document.getElementById('lbitr').style.display = "none";
		else document.getElementById('lbitr').style.display = "inline-block";

		if (document.getElementById('descr').innerHTML == "")
			document.getElementById('ldescr').style.display = "none";
		else document.getElementById('ldescr').style.display = "inline-block";

		if (document.getElementById('genre').innerHTML == "")
			document.getElementById('lgenre').style.display = "none";
		else document.getElementById('lgenre').style.display = "inline-block";

	} else {
		document.getElementById('lnot1').style.display = "none";
		document.getElementById('lbitr').style.display = "none";
		document.getElementById('ldescr').style.display = "none";
		document.getElementById('lgenre').style.display = "none";
	}
	setMainHeight("tab-content1");
}

function icyResp(arr) {
	document.getElementById('curst').innerHTML = arr["curst"].replace(/\\/g, "");
	select = document.getElementById('stationsSelect');
	opt = select.options;
	for (i = 0; i < maxStation; i++) {
		id = opt[i].value.split(":");
		id = id[0];
		if (id == document.getElementById('curst').innerHTML) break;
	}
	if (i == maxStation) i = 0;
	select.selectedIndex = i;
	if ((arr["descr"] == "") || (!document.getElementById('Full').checked))
		document.getElementById('ldescr').style.display = "none";
	else document.getElementById('ldescr').style.display = "inline-block";
	document.getElementById('descr').innerHTML = arr["descr"].replace(/\\/g, "");
	document.getElementById('name').innerHTML = arr["name"].replace(/\\/g, "");
	if ((arr["bitr"] == "") || (!document.getElementById('Full').checked)) { document.getElementById('lbitr').style.display = "none"; }
	else document.getElementById('lbitr').style.display = "inline-block";
	document.getElementById('bitr').innerHTML = arr["bitr"].replace(/\\/g, "") + " kB/s";
	if (arr["bitr"] == "") document.getElementById('bitr').innerHTML = "";
	if (((arr["not1"] == "") && (arr["not2"] == "")) || (!document.getElementById('Full').checked)) document.getElementById('lnot1').style.display = "none";
	else document.getElementById('lnot1').style.display = "inline-block";
	document.getElementById('not1').innerHTML = arr["not1"].replace(/\\/g, "").replace(/^<BR>/, "");
	document.getElementById('not2').innerHTML = arr["not2"].replace(/\\/g, "");
	if ((arr["genre"] == "") || (!document.getElementById('Full').checked))
		document.getElementById('lgenre').style.display = "none";
	else document.getElementById('lgenre').style.display = "inline-block";
	document.getElementById('genre').innerHTML = arr["genre"].replace(/\\/g, "");
	if ((arr["url1"] == "") || (arr["url1"] == " ")) {
		document.getElementById('lurl').style.display = "none";
		document.getElementById('icon').style.display = "none";
	}
	else {
		document.getElementById('lurl').style.display = "inline-block";
		document.getElementById('icon').style.display = "inline-block";
		$url = arr["url1"].replace(/\\/g, "").replace(/ /g, "");
		if ($url == 'http://www.icecast.org/')
			document.getElementById('icon').src = "/logo.png";
		else
			document.getElementById('icon').src = "http://www.google.com/s2/favicons?domain_url=" + $url;
	}
	$url = arr["url1"].replace(/\\/g, "");
	document.getElementById('url1').innerHTML = $url;
	document.getElementById('url2').href = $url;
	if (arr["meta"] == "") { document.getElementById('meta').innerHTML = karadio; setMainHeight(curtab); }
	if (arr["meta"]) document.getElementById('meta').innerHTML = arr["meta"].replace(/\\/g, "");
	changeTitle(document.getElementById('meta').innerHTML);
	if (typeof arr["auto"] != 'undefined')  // undefined for websocket
		if (arr["auto"] == "1")
			document.getElementById("aplay").setAttribute("checked", "");
		else
			document.getElementById("aplay").removeAttribute("checked");
	setMainHeight(curtab);
}
function soundResp(arr) {
	document.getElementById('vol_range').value = arr["vol"].replace(/\\/g, "");
	document.getElementById('treble_range').value = arr["treb"].replace(/\\/g, "");
	document.getElementById('bass_range').value = arr["bass"].replace(/\\/g, "");
	document.getElementById('treblefreq_range').value = arr["tfreq"].replace(/\\/g, "");
	document.getElementById('bassfreq_range').value = arr["bfreq"].replace(/\\/g, "");
	document.getElementById('spacial_range').value = arr["spac"].replace(/\\/g, "");
	onRangeVolChange(document.getElementById('vol_range').value, false);
	onRangeChange('treble_range', 'treble_span', 1.5, false, true);
	onRangeChange('bass_range', 'bass_span', 1, false, true);
	onRangeChangeFreqTreble('treblefreq_range', 'treblefreq_span', 1, false, true);
	onRangeChangeFreqBass('bassfreq_range', 'bassfreq_span', 10, false, true);
	onRangeChangeSpatial('spacial_range', 'spacial_span', true);
}
function refresh() {
	var xhr = new XMLHttpRequest();
	xhr.onreadystatechange = function () {
		if (xhr.readyState == 4 && xhr.status == 200) {
			try {
				var arr = JSON.parse(xhr.responseText);
				icyResp(arr);
				soundResp(arr);
			} catch (e) { console.log("error" + e); }
		}
	}
	try {
		xhr.open("POST", "icy", false);
		xhr.setRequestHeader(content, cjson);
		xhr.send();
		websocket.send("monitor");
	} catch (e) { console.log("error" + e); }
}
// change the theme
function theme() {
	websocket.send("theme");
	window.location.reload(true); // force reload from the server
}

function resetEQ() {
	document.getElementById('treble_range').value = 0;
	onRangeChange('treble_range', 'treble_span', 1.5, false);
	document.getElementById('bass_range').value = 0;
	onRangeChange('bass_range', 'bass_span', 1, false);
	document.getElementById('treblefreq_range').value = 1;
	onRangeChangeFreqTreble('treblefreq_range', 'treblefreq_span', 1, false);
	document.getElementById('bassfreq_range').value = 2;
	onRangeChangeFreqBass('bassfreq_range', 'bassfreq_span', 10, false);
	document.getElementById('spacial_range').value = 0;
	onRangeChangeSpatial('spacial_range', 'spacial_span');
}

function onRangeChange($range, $spanid, $mul, $rotate, $nosave) {
	var val = document.getElementById($range).value;
	if ($rotate) val = document.getElementById($range).max - val;
	document.getElementById($spanid).innerHTML = (val * $mul) + " dB";
	if (typeof ($nosave) == 'undefined') saveSoundSettings();
}
function onRangeChangeFreqTreble($range, $spanid, $mul, $rotate, $nosave) {
	var val = document.getElementById($range).value;
	if ($rotate) val = document.getElementById($range).max - val;
	document.getElementById($spanid).innerHTML = "From " + (val * $mul) + " kHz";
	if (typeof ($nosave) == 'undefined') saveSoundSettings();
}
function onRangeChangeFreqBass($range, $spanid, $mul, $rotate, $nosave) {
	var val = document.getElementById($range).value;
	if ($rotate) val = document.getElementById($range).max - val;
	document.getElementById($spanid).innerHTML = "Under " + (val * $mul) + " Hz";
	if (typeof ($nosave) == 'undefined') saveSoundSettings();
}
function onRangeChangeSpatial($range, $spanid, $nosave) {
	var val = document.getElementById($range).value,
		label;
	switch (val) {
		case '0': label = "Off"; break;
		case '1': label = "Minimal"; break;
		case '2': label = "Normal"; break;
		case '3': label = "Maximal"; break;
	}
	document.getElementById($spanid).innerHTML = label;
	if (typeof ($nosave) == 'undefined') saveSoundSettings();
}
function onRangeVolChange(value, local) {
	// UI shows Volume from 0 mute to 23 max no log10 conversion
	document.getElementById('vol1_span').innerHTML = value;
	document.getElementById('vol_span').innerHTML = value;
	document.getElementById('vol_range').value = value;
	document.getElementById('vol1_range').value = value;

	if (local) {
		const xhr = new XMLHttpRequest();
		xhr.open("POST", "soundvol", false);
		xhr.setRequestHeader("Content-Type", "application/x-www-form-urlencoded");
		xhr.send("vol=" + value + "&");
	}
}
function wifi(valid) {
	var xhr = new XMLHttpRequest();
	xhr.onreadystatechange = function () {
		if (xhr.readyState == 4 && xhr.status == 200) {
			var arr = JSON.parse(xhr.responseText);
			console.log(arr);
			document.getElementById('ssid').value = arr["ssid"];
			document.getElementById('passwd').value = "*Hidden*";
			document.getElementById('ssid2').value = arr["ssid2"];
			document.getElementById('passwd2').value = "*Hidden*";
			document.getElementById('BTname').value = arr["BTname"];
			document.getElementById('BTpass').value = arr["BTpass"];
			document.getElementById('ip').value = arr["ip"];
			chkip(document.getElementById('ip'));
			document.getElementById('mask').value = arr["msk"];
			chkip(document.getElementById('mask'));
			document.getElementById('gw').value = arr["gw"];
			chkip(document.getElementById('gw'));
			document.getElementById('ip2').value = arr["ip2"];
			chkip(document.getElementById('ip2'));
			document.getElementById('mask2').value = arr["msk2"];
			chkip(document.getElementById('mask2'));
			document.getElementById('gw2').value = arr["gw2"];
			chkip(document.getElementById('gw2'));
			document.getElementById('ua').value = arr["ua"];
			document.getElementById('host').value = arr["host"];
			document.getElementById('tzo').value = arr["tzo"];
			if (arr["dhcp"] == "1")
				document.getElementById("dhcp").setAttribute("checked", "");
			else
				document.getElementById("dhcp").removeAttribute("checked");
			if (arr["dhcp2"] == "1")
				document.getElementById("dhcp2").setAttribute("checked", "");
			else
				document.getElementById("dhcp2").removeAttribute("checked");
			document.getElementById('Mac').innerHTML = arr["mac"];
			clickdhcp();
			clickdhcp2();
			console.log(arr);
		}
	}
	xhr.open("POST", "wifi", false);
	xhr.setRequestHeader(content, ctype);
	var debug = "valid=" + valid
		+ "&ssid=" + encodeURIComponent(document.getElementById('ssid').value)
		+ "&pasw=" + encodeURIComponent(document.getElementById('passwd').value)
		+ "&ssid2=" + encodeURIComponent(document.getElementById('ssid2').value)
		+ "&pasw2=" + encodeURIComponent(document.getElementById('passwd2').value)
		+ "&ip=" + document.getElementById('ip').value
		+ "&msk=" + document.getElementById('mask').value
		+ "&gw=" + document.getElementById('gw').value
		+ "&ip2=" + document.getElementById('ip2').value
		+ "&msk2=" + document.getElementById('mask2').value
		+ "&gw2=" + document.getElementById('gw2').value
		+ "&ua=" + encodeURIComponent(document.getElementById('ua').value)
		+ "&host=" + encodeURIComponent(document.getElementById('host').value)
		+ "&tzo=" + (document.getElementById('tzo').value)
		+ "&dhcp=" + document.getElementById('dhcp').checked
		+ "&dhcp2=" + document.getElementById('dhcp2').checked
		+ "&BTname=" + encodeURIComponent(document.getElementById('BTname').value)
		+ "&BTpass=" + encodeURIComponent(document.getElementById('BTpass').value) + "&";
	console.log(debug);
	xhr.send(debug);
}
function btForget() {
	// Send CLI command to backend
	websocket.send("forget");
	alert('All bonded Bluetooth devices will be deleted.');
}
function validateBT() {
	var btname = document.getElementById("BTname").value;
	var btpass = document.getElementById("BTpass").value;
	var xhr = new XMLHttpRequest();
	xhr.onreadystatechange = function () {
		if (xhr.readyState == 4 && xhr.status == 200) {
			alert("Bluetooth settings updated!");
		}
	};
	xhr.open("POST", "hardware", true);
	xhr.setRequestHeader(content, ctype);
	xhr.send("valid=3&BTname=" + encodeURIComponent(btname) + "&BTpass=" + encodeURIComponent(btpass));
}
function hardware(valid) {
	var i, coutput;
	var xhr = new XMLHttpRequest();
	xhr.onreadystatechange = function () {
		if (xhr.readyState == 4 && xhr.status == 200) {
			var arr = JSON.parse(xhr.responseText);
			document.getElementById("output" + arr['coutput']).checked = true;
			if (arr['coutput'] != "4") {
				document.getElementById("vs1052Only").style.display = "none";
			}
			else {
				document.getElementById("vs1052Only").style.display = "run-in";
			}
			if (arr["BTenabled"] != "1") {
				document.getElementById("bt_section").style.display = "none";
			} else {
				document.getElementById("bt_section").style.display = "block";
			}
		}
	}
	xhr.open("POST", "hardware", false);
	xhr.setRequestHeader(content, ctype);
	for (i = 0; i < 6; i++) if (document.getElementById('output' + i).checked) break;
	if (i == 6) coutput = 0;
	xhr.send("valid=" + valid
		+ "&coutput=" + i
		+ "&");
}
// Convert #RRGGBB to RGB565 and back to #RRGGBB to simulate TFT limitations
function limitToRGB565(hexColor) {
	if (!hexColor || hexColor.charAt(0) !== '#') return "#000000";

	// Extract 8-bit channels
	let r = parseInt(hexColor.substring(1, 3), 16);
	let g = parseInt(hexColor.substring(3, 5), 16);
	let b = parseInt(hexColor.substring(5, 7), 16);

	// Quantize to RGB565
	let r5 = (r >> 3) & 0x1F;
	let g6 = (g >> 2) & 0x3F;
	let b5 = (b >> 3) & 0x1F;

	// Scale back to 24-bit for Canvas rendering
	let r8 = Math.round((r5 * 255) / 31);
	let g8 = Math.round((g6 * 255) / 63);
	let b8 = Math.round((b5 * 255) / 31);

	return "#" +
		("0" + r8.toString(16)).slice(-2) +
		("0" + g8.toString(16)).slice(-2) +
		("0" + b8.toString(16)).slice(-2);
}
// Update color picker value based on dropdown selection
function chgElement() {
	const pck = document.getElementById('p_val');
	const sel = document.getElementById('sel');
	if (pck && sel) {
		pck.value = window.palColors[sel.value] || "#000000";
		draw();
	}
}
// Update color array, force pickcolor tool to RGB565, and redraw canvas
function updColor(v) {
	const sel = document.getElementById('sel');
	const pck = document.getElementById('p_val');

	// Force the selected color to fit RGB565 space immediately
	let limitedColor = limitToRGB565(v);

	window.palColors[sel.value] = limitedColor;
	if (pck) pck.value = limitedColor; // Sync the browser's color picker tool

	draw();
}
// Parse JSON from ESP32 response and refresh view
function parseResponse(responseText) {
	var colors = JSON.parse(responseText).colors;
	for (var i = 0; i < colors.length; i++) {
		window.palColors[i] = colors[i];
	}
	chgElement();
	draw();
}

// Fetch current palette configuration from ESP32 NVS
function loadDisplayPalette() {
	var xhr = new XMLHttpRequest();
	xhr.onreadystatechange = function () {
		if (xhr.readyState == 4 && xhr.status == 200) parseResponse(xhr.responseText);
	};
	xhr.open("POST", "palette", true);
	xhr.setRequestHeader(content, ctype); // Uses global network headers from your fork
	xhr.send("save=0&");
}

// Save modified palette config to ESP32 NVS
function saveDisplayPalette() {
	document.getElementById("paletteStatus").textContent = "Saving...";
	var xhr = new XMLHttpRequest();
	xhr.onreadystatechange = function () {
		if (xhr.readyState == 4 && xhr.status == 200) {
			parseResponse(xhr.responseText);
			document.getElementById("paletteStatus").textContent = "Saved";
		}
	};
	var data = "save=1";
	for (var i = 0; i < window.palColors.length; i++) {
		data += "&color" + i + "=" + window.palColors[i].substring(1);
	}
	xhr.open("POST", "palette", true);
	xhr.setRequestHeader(content, ctype);
	xhr.send(data + "&");
}

// Render a fixed design sample independent of the device's current state.
function draw() {
	if (!cx) {
		cv = document.getElementById('scr');
		if (!cv) return;
		cx = cv.getContext('2d');
	}

	// Apply RGB565 filter to the active palette array
	let c = window.palColors.map(color => limitToRGB565(color));

	cx.textBaseline = "top";
	cx.textAlign = "left";
	cx.fillStyle = c[3];
	cx.fillRect(0, 0, 320, 240);

	// Main radio screen.
	cx.fillStyle = c[0];
	cx.fillRect(0, 0, 320, 48);
	cx.fillStyle = c[1];
	cx.font = "bold 19px monospace";
	cx.textAlign = "center";
	cx.fillText("HH:MM", 166, 14);

	// The station-name row is black with body text on the 320x240 radio layout.
	cx.fillStyle = c[3];
	cx.fillRect(0, 48, 320, 20);
	cx.fillStyle = c[2];
	cx.textAlign = "left";
	cx.font = "16px monospace";
	cx.fillText("1. Station name", 1, 49);
	cx.fillStyle = c[4];
	cx.fillText("Station line 1", 0, 67);
	cx.fillStyle = c[6];
	cx.fillText("Station line 2", 0, 86);
	const separatorGradient = cx.createLinearGradient(0, 0, 320, 0);
	separatorGradient.addColorStop(0, c[7]);
	separatorGradient.addColorStop(1, c[8]);
	cx.fillStyle = separatorGradient;
	cx.fillRect(0, 107, 320, 2);
	cx.fillStyle = c[7];
	cx.fillText("Title line 1", 0, 111);
	cx.fillStyle = c[8];
	cx.font = "bold 32px monospace";
	cx.textAlign = "center";
	cx.textBaseline = "middle";
	cx.fillText("HH:MM", 160, 140);
	cx.textBaseline = "top";
	cx.textAlign = "left";
	cx.font = "16px monospace";
	cx.fillStyle = c[8];
	cx.fillText("Title line 2", 0, 165);
	// The stime IP uses status text; RSSI uses header text in the firmware.
	cx.fillStyle = c[5];
	cx.font = "14px monospace";
	cx.fillText("IP: 192.168.1.100", 4, 190);
	cx.fillStyle = c[1];
	cx.fillText("RSSI: -56 dBm", 4, 208);

	// Fixed designer samples, independent of the device's current state.
	const volume = 0.65;
	const battery = 0.99;
	cx.strokeStyle = c[10];
	cx.strokeRect(0, 230, 160, 8);
	cx.strokeStyle = c[13];
	cx.strokeRect(160, 230, 160, 8);
	cx.fillStyle = c[3];
	cx.fillRect(1, 231, 158, 6);
	cx.fillRect(161, 231, 158, 6);
	cx.fillStyle = c[11];
	cx.fillRect(1, 231, 158 * volume, 6);
	const batteryFillWidth = 158 * battery;
	for (let pixel = 0; pixel < batteryFillWidth; pixel++) {
		const percent = Math.round((pixel / Math.max(1, batteryFillWidth - 1)) * 100);
		cx.fillStyle = limitToRGB565(blendDisplayColors(c[15], c[16], percent));
		cx.fillRect(161 + pixel, 231, 1, 6);
	}
}

function blendDisplayColors(low, high, percent) {
	const lowChannels = low.match(/[0-9a-f]{2}/gi).map(value => parseInt(value, 16));
	const highChannels = high.match(/[0-9a-f]{2}/gi).map(value => parseInt(value, 16));
	const channels = lowChannels.map((value, index) =>
		Math.round(value + ((highChannels[index] - value) * percent) / 100)
	);
	return "#" + channels.map(value => ("0" + value.toString(16)).slice(-2)).join("");
}

function instantPlay() {
	var curl;
	try {
		var xhr = new XMLHttpRequest();
		xhr.open("POST", "instant_play", false);
		xhr.setRequestHeader(content, ctype);
		curl = document.getElementById('instant_path').value;
		if (!(curl.substring(0, 1) === "/")) curl = "/" + curl;
		//		document.getElementById('instant_url').value = document.getElementById('instant_url').value.replace(/^https?:\/\//,'');
		curl = fixedEncodeURIComponent(curl);
		xhr.send("url=" + document.getElementById('instant_url').value + "&port=" + document.getElementById('instant_port').value + "&path=" + curl + "&");
	} catch (e) { console.log("error" + e); }
}

function buildAddURL() {

	if (document.getElementById('add_path').value == "")
		document.getElementById('add_path').value = "/";
	var str = document.getElementById('add_url').value;
	if (str.toLowerCase().startsWith('https', 0)) {
		if (document.getElementById('add_port').value == "")
			document.getElementById('add_port').value = "443";
		document.getElementById('add_URL').value = document.getElementById('add_url').value + ':' +
			document.getElementById('add_port').value + document.getElementById('add_path').value;
	}
	else {
		if (document.getElementById('add_port').value == "")
			document.getElementById('add_port').value = "80";
		document.getElementById('add_URL').value = "http://" + document.getElementById('add_url').value + ':' +
			document.getElementById('add_port').value + document.getElementById('add_path').value;
	}
}

function buildURL() {

	if (document.getElementById('instant_path').value == "")
		document.getElementById('instant_path').value = "/";
	var str = document.getElementById('instant_url').value;
	if (str.toLowerCase().startsWith('https', 0)) {
		if (document.getElementById('instant_port').value == "")
			document.getElementById('instant_port').value = "443";
		document.getElementById('instant_URL').value = document.getElementById('instant_url').value + ':' +
			document.getElementById('instant_port').value + document.getElementById('instant_path').value;
	}
	else {
		if (document.getElementById('instant_port').value == "")
			document.getElementById('instant_port').value = "80";
		document.getElementById('instant_URL').value = "http://" + document.getElementById('instant_url').value + ':' +
			document.getElementById('instant_port').value + document.getElementById('instant_path').value;
	}
}

function parseEditURL() {
	var a = document.createElement('a');
	a.href = document.getElementById('add_URL').value;
	if (a.href.toLowerCase() != location.hostname) {
		if (a.href.startsWith("https"))
			document.getElementById('add_url').value = "https://" + a.hostname;
		else
			document.getElementById('add_url').value = a.hostname;
	}
	else {
		if (!a.href.toLowerCase().startsWith("https"))
			document.getElementById('add_URL').value = "http://" + document.getElementById('add_URL').value;
		a.href = document.getElementById('add_URL').value;
		document.getElementById('add_url').value = a.hostname;
	}
	if (a.port == "")
		if (a.href.toLowerCase().startsWith("https"))
			document.getElementById('add_port').value = "443";
		else
			document.getElementById('add_port').value = "80";
	else document.getElementById('add_port').value = a.port;
	document.getElementById('add_path').value = a.pathname + a.search + a.hash;
}

function parseInstantURL() {
	var a = document.createElement('a');
	a.href = document.getElementById('instant_URL').value;
	if (a.href.toLowerCase() != location.hostname) {
		if (a.href.startsWith("https"))
			document.getElementById('instant_url').value = "https://" + a.hostname;
		else
			document.getElementById('instant_url').value = a.hostname;
	}
	else {
		if (!a.href.toLowerCase().startsWith("https"))
			document.getElementById('instant_URL').value = "http://" + document.getElementById('instant_URL').value;
		a.href = document.getElementById('instant_URL').value;
		document.getElementById('instant_url').value = a.hostname;
	}
	if (a.port == "")
		if (a.href.toLowerCase().startsWith("https"))
			document.getElementById('instant_port').value = "443";
		else
			document.getElementById('instant_port').value = "80";
	else document.getElementById('instant_port').value = a.port;
	document.getElementById('instant_path').value = a.pathname + a.search + a.hash;
}

function prevStation() {
	var select = document.getElementById('stationsSelect').selectedIndex;
	if (select > 0) {
		document.getElementById('stationsSelect').selectedIndex = select - 1;
		Select();
	}
}
function nextStation() {
	var select = document.getElementById('stationsSelect').selectedIndex;
	if (select < document.getElementById('stationsSelect').length - 1) {
		document.getElementById('stationsSelect').selectedIndex = select + 1;
		Select();
	}
}
// autoplay checked or unchecked
function autoplay() {
	var xhr = new XMLHttpRequest();
	try {
		xhr.open("POST", "auto", false);
		xhr.setRequestHeader(content, ctype);
		xhr.send("id=" + document.getElementById('aplay').checked + "&");
	} catch (e) { console.log("error" + e); }
}

//ask for the state of autoplay
function autostart() {
	var xhr = new XMLHttpRequest();
	xhr.onreadystatechange = function () {
		if (xhr.readyState == 4 && xhr.status == 200) {
			var arr = JSON.parse(xhr.responseText);
			if (arr["rauto"] == "1")
				document.getElementById("aplay").setAttribute("checked", "");
			else
				document.getElementById("aplay").removeAttribute("checked");
		}
	}
	try {
		xhr.open("POST", "rauto", false); // request auto state
		xhr.setRequestHeader(content, ctype);
		xhr.send("&");
	} catch (e) { console.log("error" + e); }
	autoplay(); // to apply the state to the backend
}
//ask for the state of the theme
function atheme() {
	var xhr = new XMLHttpRequest();
	xhr.onreadystatechange = function () {
		if (xhr.readyState == 4 && xhr.status == 200) {
			var arr = JSON.parse(xhr.responseText);
			themeIn = arr["theme"];
		}
	}
	try {
		xhr.open("POST", "theme", false); // request auto state
		xhr.setRequestHeader(content, ctype);
		xhr.send("&");
	} catch (e) { console.log("error" + e); }
}

function Select() {
	if (document.getElementById('aplay').checked)
		playStation();
}

function setEditBackground(tr) {
	if (themeIn == '1')
		tr.style.background = "#1a3c56";
	else
		tr.style.background = "rgb(185, 213, 236)";
}
function playEditStation(tr) {
	if (stchanged) stChanged();
	id = tr.cells[0].innerText;
	if ((editPlaying) && (editIndex == tr)) {
		stopStation();
		tr.style.background = "initial";
		//		editPlaying = false;
		editIndex = 0;
	}
	else {
		if (editIndex != 0) editIndex.style.background = "initial";
		wsplayStation(id); // select the station in the list
		//		editPlaying = true;
		editIndex = tr;
		//		getComputedStyle(element).getPropertyValue('--color-font-general');
		setEditBackground(tr);
		playStation(); //play it 
	}
}

function playStation() {
	var select, id;
	try {
		//	checkwebsocket();
		mpause();
		select = document.getElementById('stationsSelect');
		id = select.options[select.selectedIndex].value.split(":");
		id = id[0];
		localStorage.setItem('selindexstore', select.selectedIndex.toString());
		var xhr = new XMLHttpRequest();
		xhr.open("POST", "play", false);
		xhr.setRequestHeader(content, ctype);
		xhr.send("id=" + id + "&");
		editPlaying = true;
	} catch (e) { console.log("error" + e); }
}
function stopStation() {
	var select = document.getElementById('stationsSelect');
	//	checkwebsocket();
	mstop();
	editPlaying = false;
	localStorage.setItem('selindexstore', select.options.selectedIndex.toString());
	try {
		var xhr = new XMLHttpRequest();
		xhr.open("POST", "stop", false);
		xhr.setRequestHeader(content, ctype);
		xhr.send();
	} catch (e) { console.log("error" + e); }
}
function saveSoundSettings() {
	var xhr = new XMLHttpRequest();
	xhr.open("POST", "sound", false);
	xhr.setRequestHeader(content, ctype);
	xhr.send(
		"&bass=" + document.getElementById('bass_range').value
		+ "&treble=" + document.getElementById('treble_range').value
		+ "&bassfreq=" + document.getElementById('bassfreq_range').value
		+ "&treblefreq=" + document.getElementById('treblefreq_range').value
		+ "&spacial=" + document.getElementById('spacial_range').value
		+ "&");
}

function fixedEncodeURIComponent(str) {
	return str.replace(/[&]/g, function (c) {
		return '%' + c.charCodeAt(0).toString(16);
	});
}
function saveStation() {
	var file = document.getElementById('add_path').value,
		url = document.getElementById('add_url').value, jfile, jname;
	name = document.getElementById('add_name').value;
	if (!(file.substring(0, 1) === "/")) file = "/" + file;
	jfile = fixedEncodeURIComponent(file);
	jname = encodeURIComponent(name);
	console.log("Path: " + file);
	console.log("JSON: " + jfile);
	console.log("Name: " + name);
	console.log("JSON: " + jname);
	//	url = url.replace(/^https?:\/\//,'');
	try {
		var xhr = new XMLHttpRequest();
		xhr.open("POST", "setStation", false);
		xhr.setRequestHeader(content, ctype);
		xhr.send("nb=" + 1 + "&id=" + document.getElementById('add_slot').value + "&url=" + url + "&name=" + jname + "&file=" + jfile + "&ovol=" + document.getElementById('ovol').value + "&port=" + document.getElementById('add_port').value + "&&");
		localStorage.setItem(document.getElementById('add_slot').value, "{\"Name\":\"" + document.getElementById('add_name').value + "\",\"URL\":\"" + url + "\",\"File\":\"" + file + "\",\"Port\":\"" + document.getElementById('add_port').value + "\",\"ovol\":\"" + document.getElementById('ovol').value + "\"}");
	} catch (e) { console.log("error save " + e); }
	abortStation(); // to erase the edit field
	loadStations();
	loadStationsList(maxStation);
}
function abortStation() {
	document.getElementById('editStationDiv').style.display = "none";
	//	setMainHeight("tab-content2");
}
function eraseStation() {
	document.getElementById('editStationDiv').style.display = "block";
	document.getElementById('add_url').value = "";
	document.getElementById('add_name').value = "";
	document.getElementById('add_path').value = "";
	document.getElementById('add_port').value = "";
	document.getElementById('ovol').value = 0;
	document.getElementById('add_URL').value = ""
}

//
function editInstantStation() {
	var arr, id = 0;

	do {
		idstr = id.toString();
		try {
			arr = JSON.parse(localStorage.getItem(idstr));
		} catch (e) { console.log("error" + e); }
		id++;
	} while (arr["URL"].length > 0);

	id--;

	if (id <= 254) {
		document.getElementById('editStationDiv').style.display = "block";
		document.getElementById('add_slot').value = id;

		document.getElementById('ovol').value = '0';

		var str = document.getElementById('instant_URL').value;
		if (str.toLowerCase().startsWith("https"))
			document.getElementById('add_URL').value = str;
		else
			document.getElementById('add_URL').value = "http://" + document.getElementById('instant_url').value + ":" + document.getElementById('instant_port').value + document.getElementById('instant_path').value;
		parseEditURL();
	} else alert("No free slot.");
}


function editStation(id) {
	var arr;
	document.getElementById('editStationDiv').style.display = "block";
	function cpedit(arr) {

		document.getElementById('add_url').value = arr["URL"];
		document.getElementById('add_name').value = arr["Name"];
		document.getElementById('add_path').value = arr["File"];
		if (arr["Port"] == "0") arr["Port"] = "";
		document.getElementById('add_port').value = arr["Port"];
		document.getElementById('ovol').value = arr["ovol"];

		var str = document.getElementById('add_url').value;
		if (str.toLowerCase().startsWith('https', 0))
			document.getElementById('add_URL').value = document.getElementById('add_url').value + ":" + document.getElementById('add_port').value + document.getElementById('add_path').value;
		else
			document.getElementById('add_URL').value = "http://" + document.getElementById('add_url').value + ":" + document.getElementById('add_port').value + document.getElementById('add_path').value;
		//			setMainHeight("tab-content2");
	}
	document.getElementById('add_slot').value = id;
	idstr = id.toString();
	if (localStorage.getItem(idstr) != null) {

		try {
			arr = JSON.parse(localStorage.getItem(idstr));
		} catch (e) { console.log("error" + e); }
		cpedit(arr);
	}
	else {
		var xhr = new XMLHttpRequest();
		xhr.onreadystatechange = function () {
			if (xhr.readyState == 4 && xhr.status == 200) {
				try {
					arr = JSON.parse(xhr.responseText);
				} catch (e) { console.log("error" + e); }
				cpedit(arr);
			}
		}
		xhr.open("POST", "getStation", false);
		xhr.setRequestHeader(content, ctype);
		xhr.send("idgp=" + id + "&");
	}
}


function refreshList() {
	promptworking(working);
	intervalid = window.setTimeout(refreshListtemp, 10);
}
function refreshListtemp() {
	if (stchanged) stChanged();
	localStorage.clear();
	loadStationsList(maxStation);
	loadStations();

	promptworking("");
	refresh();
}
function clearList() {
	promptworking(working);
	if (confirm("Warning: This will clear all stations.\n Be sure to save station before.\nClear now?")) {
		var xhr = new XMLHttpRequest();
		xhr.open("POST", "clear", false);
		xhr.setRequestHeader(content, ctype);
		xhr.send();
		refreshList();
		window.setTimeout(loadStations, 10);
	}
	else promptworking("");
}

function upgrade() {
	try {
		var xhr = new XMLHttpRequest();
		xhr.open("POST", "upgrade", false);
		xhr.setRequestHeader(content, ctype);
		xhr.send();
	} catch (e) { console.log("error" + e); }

	//	alert("Rebooting to the new release\nPlease refresh the page in few seconds.");
}
function radiotoggle() {
	websocket.send("toggle");
	alert('Toggle between WebRadio and Bluetooth Mode.');
}

// function checkhistory() {
// 	if (window.XDomainRequest) {
// 		xhr = new XDomainRequest();
// 	} else if (window.XMLHttpRequest) {
// 		var xhr = new XMLHttpRequest();
// 	}
// 	xhr.onload = function () {
// 		document.getElementById('History').innerHTML = xhr.responseText;
// 	}
// 	xhr.open("GET", "http://KaraDio.karawin.fr/history132.php", false);
// 	try {
// 		xhr.send(null);
// 	} catch (e) { ; }
// 	setMainHeight(curtab);
// }
//load the version and history html
// function checkversion() {
// 	if (window.XDomainRequest) {
// 		xhr = new XDomainRequest();
// 	} else if (window.XMLHttpRequest) {
// 		var xhr = new XMLHttpRequest();
// 	}
// 	xhr.onload = function () {
// 		document.getElementById('Version').innerHTML = xhr.responseText;
// 		document.getElementById('newrelease').innerHTML = document.getElementById('firmware_last').innerHTML;
// 	}
// 	xhr.open("GET", "http://KaraDio.karawin.fr/version32.php", false);
// 	try {
// 		xhr.send(null);
// 	} catch (e) { ; }
// }

// refresh the stations list by reading a file
function downloadStations() {
	var i, indmax, tosend, arr, reader, lines, line, file;
	if (window.File && window.FileReader && window.FileList && window.Blob) {
		reader = new FileReader();
		var xhr = new XMLHttpRequest();
		xhr.onreadystatechange = function () {
			promptworking(working); // some time to display promptworking
		}
		reader.onload = function (e) {
			function fillInfo(ind, arri) {
				if (!arri["ovol"]) arri["ovol"] = "0";
				tosend = tosend + "&id=" + ind + "&url=" + arri["URL"] + "&name=" + arri["Name"] + "&file=" + fixedEncodeURIComponent(arri["File"]) + "&port=" + arri["Port"] + "&ovol=" + arri["ovol"] + "&";
				localStorage.setItem(ind, "{\"Name\":\"" + arri["Name"] + "\",\"URL\":\"" + arri["URL"] + "\",\"File\":\"" + arri["File"] + "\",\"Port\":\"" + arri["Port"] + "\",\"ovol\":\"" + arri["ovol"] + "\"}");
			}
			// Entire file
			//console.log(this.result);
			// By lines
			lines = this.result.split('\n');
			localStorage.clear();
			indmax = 3;
			line = 0;
			try {
				tosend = "nb=" + indmax;
				for (i = 0; i < indmax; i++) {
					arr = JSON.parse(lines[i]);
					fillInfo(i, arr);
				}
				xhr.open("POST", "setStation", false);
				xhr.setRequestHeader(content, ctype);
				//				console.log("post "+tosend);
				xhr.send(tosend);
			} catch (e) { console.log("error " + e + " " + tosend); }
			//			}
			indmax = 4;
			for (line = 3; line < lines.length; line += indmax) {
				//				console.log(lines[line]);
				try {
					tosend = "nb=" + indmax;
					for (i = 0; (i < indmax) && ((line + i) < maxStation); i++) {
						if (lines[line + i] != "")
							arr = JSON.parse(lines[line + i]);
						fillInfo(line + i, arr);
					}
					if (i > 0) {
						xhr.open("POST", "setStation", false);
						xhr.setRequestHeader(content, ctype);
						xhr.send(tosend);
					}
				} catch (e) { console.log("error " + e + " " + tosend); }

			}
			loadStationsList(maxStation);

		};
		file = document.getElementById('fileload').files[0];
		if (file == null) alert("Please select a file");
		else {
			promptworking(working);
			reader.readAsText(file);
		}
	}
}
function dragStart(ev) {
	ev.dataTransfer.setData("Text", ev.target.id);
}

function moveNodes(a, b) {
	var pa1 = a.parentNode, sib = b.nextSibling, txt;
	if (sib === a) sib = sib.nextSibling;
	pa1.insertBefore(a, b);
	txt = 0;
	for (txt = 0; txt < maxStation; txt++) {
		pa1.rows[txt].cells[0].innerText = txt.toString();
		pa1.rows[txt].cells[3].innerHTML = b.parentNode.rows[txt].cells[3].innerHTML;
	}
	stchanged = true;
	document.getElementById("stsave").disabled = false;
}
function dragDrop(ev) {
	ev.preventDefault();
	var TRStart = document.getElementById(ev.dataTransfer.getData("text"));
	var TRDrop = document.getElementById(ev.currentTarget.id);
	moveNodes(TRStart, TRDrop);
}
function allowDrop(ev) {
	ev.preventDefault();
}

function stChanged() {
	var i, indmax, tosend, index, tbody = document.getElementById("stationsTable").getElementsByTagName('tbody')[0];
	function fillInfo(ind) {
		var parser = document.createElement('a');

		id = tbody.rows[ind].cells[0].innerText;
		name = tbody.rows[ind].cells[1].innerText;
		furl = tbody.rows[ind].cells[2].innerText;
		if (furl.startsWith("https")) {
			parser.href = furl;
			url = "https://" + parser.hostname;
		}
		else {
			parser.href = "http://" + furl;
			url = parser.hostname;
		}

		file = parser.pathname + parser.hash + parser.search;
		port = parser.port;
		if (!port)
			if (furl.startsWith("https"))
				port = 443;
			else
				port = 80;
		/*				file=tbody.rows[ind].cells[3].innerText;
						port= tbody.rows[ind].cells[4].innerText;*/
		ovol = tbody.rows[ind].cells[3].innerText;
		localStorage.setItem(id, JSON.stringify({
			"Name": name,
			"URL": url,
			"File": file,
			"Port": port,
			"ovol": ovol
		}));
		tosend = tosend
			+ "&id=" + encodeURIComponent(id)
			+ "&url=" + url
			+ "&name=" + encodeURIComponent(name)
			+ "&file=" + encodeURIComponent(file)
			+ "&port=" + encodeURIComponent(port)
			+ "&ovol=" + encodeURIComponent(ovol) + "&";
	}
	promptworking(working); // some time to display promptworking
	if (stchanged && confirm("The list is modified. Do you want to save the modified list?")) {
		var xhr = new XMLHttpRequest();
		xhr.onreadystatechange = function () {
		}
		promptworking(working); // some time to display promptworking
		localStorage.clear();
		indmax = 7;
		index = 0;
		{
			try {
				tosend = "nb=" + indmax;
				for (i = 0; i < indmax && i < maxStation; i++)
					fillInfo(index + i);
				xhr.open("POST", "setStation", false);
				xhr.setRequestHeader(content, ctype);
				xhr.send(tosend);
			} catch (e) { console.log("error " + e); }
		}
		indmax = 8;
		for (index = 7; index < maxStation; index += indmax) {
			try {
				var batchCount = Math.min(indmax, maxStation - index);
				tosend = "nb=" + batchCount;
				for (i = 0; i < batchCount; i++)
					fillInfo(index + i);
				xhr.open("POST", "setStation", false);
				xhr.setRequestHeader(content, ctype);
				xhr.send(tosend);
			} catch (e) { console.log("error " + e); }
		}
		loadStationsList(maxStation);
	}
	else
		if (stchanged)
			loadStations();
	stchanged = false;
	document.getElementById("stsave").disabled = true;
	promptworking("");
	setMainHeight(curtab);
}
//Load the Stations table
function loadStations() {
	var new_tbody = document.createElement('tbody'),
		idlist, select,
		id = 0;
	function cploadStations(id, arr) {
		tr = document.createElement('TR'),
			td = document.createElement('TD');
		tr.draggable = "true";
		tr.id = "tr" + id.toString();
		tr.ondragstart = dragStart;
		tr.ondrop = dragDrop;
		tr.ondragover = allowDrop;
		td.appendChild(document.createTextNode(id));
		td.setAttribute('onclick', 'playEditStation(this.parentNode);');
		tr.appendChild(td);
		// Name
		td = document.createElement('TD');
		td.style = "word-break: break-all;overflow-wrap: break-word; word-wrap: break-word;";
		td.setAttribute('onclick', 'playEditStation(this.parentNode);');
		if (arr["Name"].length > 116) arr["Name"] = "Error";
		td.appendChild(document.createTextNode(arr["Name"]));
		tr.appendChild(td);
		// URL
		td = document.createElement('TD');
		td.style = "word-break: break-all;overflow-wrap: break-word; word-wrap: break-word;";
		td.setAttribute('onclick', 'playEditStation(this.parentNode);');
		if (arr["Name"].length > 0) {
			if (arr["URL"].length > 116) arr["URL"] = "Error";
			if (arr["File"].length > 116) arr["File"] = "Error";
			if (arr["Port"].length > 116) arr["Port"] = "Error";
			td.appendChild(document.createTextNode(arr["URL"] + ":" + arr["Port"] + arr["File"]));
		} else
			td.appendChild(document.createTextNode(""));
		tr.appendChild(td);
		// Ovol
		td = document.createElement('TD');
		td.style = "word-break: break-all;overflow-wrap: break-word; word-wrap: break-word;";
		td.setAttribute('onclick', 'playEditStation(this.parentNode);');
		if (arr["ovol"].length > 116) arr["ovol"] = "Error";
		td.appendChild(document.createTextNode(arr["ovol"]));
		tr.appendChild(td);

		// edit button			
		td = document.createElement('TD');
		td.style = "text-align: center; vertical-align: middle;";
		td.innerHTML = "<a href=\"javascript:void(0)\" onClick=\"editStation(" + id + ")\">Edit</a>";
		tr.appendChild(td);
		if (idlist === idstr) {
			setEditBackground(tr);
			editIndex = tr;
			editPlaying = true;
		}
		new_tbody.appendChild(tr);
	}
	select = document.getElementById('stationsSelect');
	try {
		idlist = select.options[select.selectedIndex].value.split(":");
		idlist = idlist[0];
	} catch (e) { idlist = 0; }
	for (id; id < maxStation; id++) {
		idstr = id.toString();
		if (localStorage.getItem(idstr) != null) {
			try {
				arr = JSON.parse(localStorage.getItem(idstr));
			} catch (e) { console.log("error" + e); }
			cploadStations(id, arr);
		}
		else
			try {
				var xhr = new XMLHttpRequest();
				xhr.onreadystatechange = function () {
					if (xhr.readyState == 4 && xhr.status == 200) {
						try {
							arr = JSON.parse(xhr.responseText);
						} catch (e) { console.log("error" + e); }
						localStorage.setItem(idstr, xhr.responseText);
						cploadStations(id, arr);
					}
				}
				xhr.open("POST", "getStation", false);
				xhr.setRequestHeader(content, ctype);
				xhr.send("idgp=" + id + "&");
			} catch (e) { console.log("error" + e); id--; }
	}

	old_tbody = document.getElementById("stationsTable").getElementsByTagName('tbody')[0];
	old_tbody.parentNode.replaceChild(new_tbody, old_tbody);
	setMainHeight("tab-content2");
}

//Load the selection with all stations
function loadStationsList(max) {
	var foundNull = false, id, opt, arr, select, liste = [], i;
	select = document.getElementById("stationsSelect");
	//clear Select
	for (i = select.options.length - 1; i >= 0; i--) {
		select.remove(i);
	}

	function cploadStationsList(id, arr) {
		foundNull = false;
		if (arr["Name"].length > 0) {
			opt = document.createElement('option');
			opt.appendChild(document.createTextNode(id + ": \t" + arr["Name"]));
			select.add(opt);
		} else foundNull = true;
		return foundNull;
	}
	select.disabled = true;
	promptworking(working);
	for (id = 0; id < max; id++) {
		idstr = id.toString();
		if (localStorage.getItem(idstr) != null) {
			try {
				arr = JSON.parse(localStorage.getItem(idstr));
			} catch (e) { console.log("error" + e); }
			foundNull = cploadStationsList(id, arr);
		}
		else
			try {
				var xhr = new XMLHttpRequest();
				xhr.onreadystatechange = function () {
					if (xhr.readyState == 4 && xhr.status == 200) {
						try {
							arr = JSON.parse(xhr.responseText);
						} catch (e) { console.log("error" + e); }
						localStorage.setItem(idstr, xhr.responseText);
						foundNull = cploadStationsList(id, arr);
					}
				}
				xhr.open("POST", "getStation", false);
				xhr.setRequestHeader(content, ctype);
				xhr.send("idgp=" + id + "&");
			} catch (e) { console.log("error" + e); id--; }
	}

	promptworking("");
	select.disabled = false;
	select.options.selectedIndex = parseInt(localStorage.getItem('selindexstore'));
}
function setMainHeight(name) {
	intervalid = window.setTimeout(setMainHeightd, 10, name);
}

function setMainHeightd(name) {
	var minh = window.innerHeight,
		h = document.getElementById(name).scrollHeight + 2 * document.getElementById("HEADER").offsetHeight + 50;
	if (h < minh) h = minh;
	document.getElementById("MAIN").style.height = h + "px";
	document.getElementById("MAINCONTENT").style.top = document.getElementById('HEADER').clientHeight + "px";
}

function resizeContent() {
	if (document.getElementById("MAINCONTENT") != null) {
		setMainHeight(curtab);
	}
}

function uploadFirmware() {
	var fileInput = document.getElementById('fwfile');
	var updatefb = document.getElementById('updatefb');
	if (!fileInput.files.length) {
		updatefb.innerText = 'Select a .bin file!';
		return;
	}
	var file = fileInput.files[0];
	if (file.size > 2015232) { // 1964K + some margin // limit for 4MB flash adjust this if your partitions are bigger
		updatefb.innerText = 'File too large! Max 1964K.';
		return;
	}
	// Check if device has a display. If yes: show PIN modal and request PIN on device.
	var hx = new XMLHttpRequest();
	hx.open('GET', '/has_display', true);
	hx.onload = function () {
		if (hx.status === 200 && hx.responseText.trim() === '1') {
			// show PIN modal and request device to display PIN
			showPinModal();
			// request the device to generate and show PIN
			generatePin();
		} else {
			// no display -> upload immediately without PIN header
			doUpload('');
		}
	};
	hx.onerror = function () {
		// On error assume no display and upload
		doUpload('');
	};
	hx.send();
}

// Request device to generate & display a one-time PIN (do not return PIN over network)
function generatePin() {
	var updatefb = document.getElementById('updatefb');
	var xhr = new XMLHttpRequest();
	xhr.open('GET', '/generate_pin', true);
	xhr.onload = function () {
		if (xhr.status === 200) {
			updatefb.innerText = 'PIN displayed on device. Enter it here and press OK.';
			var mf = document.getElementById('modalFb');
			if (mf) mf.innerText = 'PIN displayed on device.';
		} else {
			updatefb.innerText = 'Could not request PIN.';
			var mf = document.getElementById('modalFb');
			if (mf) mf.innerText = 'Could not request PIN.';
		}
	};
	xhr.onerror = function () { updatefb.innerText = 'Request failed.'; document.getElementById('modalFb').innerText = 'Request failed.'; };
	xhr.send();
	updatefb.innerText = 'Requesting PIN...';
}

function showPinModal() {
	var m = document.getElementById('pinModal');
	if (!m) return;
	m.style.display = 'block';
	var pin = document.getElementById('modalPin');
	if (pin) { pin.value = ''; pin.focus(); }
	var mf = document.getElementById('modalFb'); if (mf) mf.innerText = '';
}

function hidePinModal() {
	var m = document.getElementById('pinModal');
	if (!m) return;
	m.style.display = 'none';
	document.getElementById('updatefb').innerText = '';
}

function uploadFirmwareWithPin() {
	var pin = document.getElementById('modalPin').value || '';
	if (pin && pin.length < 4) pin = pin.padStart(4, '0');
	// start upload with provided PIN (modal will be closed by doUpload)
	hidePinModal();
	doUpload(pin);
}

function doUpload(pin) {
	var fileInput = document.getElementById('fwfile');
	var updatefb = document.getElementById('updatefb');
	if (!fileInput.files.length) {
		updatefb.innerText = 'Select a .bin file!';
		return;
	}
	var file = fileInput.files[0];
	if (file.size > 2015232) {
		updatefb.innerText = 'File too large! Max 1964K.';
		return;
	}
	var xhr = new XMLHttpRequest();
	xhr.open('POST', '/upload', true);
	if (pin && pin.length > 0) {
		try { xhr.setRequestHeader('X-OTA-PIN', btoa(pin)); } catch (e) { updatefb.innerText = 'PIN encoding error'; return; }
	}
	xhr.onload = function () {
		updatefb.innerText = xhr.responseText;
		if (xhr.responseText.includes('OTA update succeeded.')) {
			setTimeout(function () { location.reload(); }, 15000);
		}
	};
	xhr.onerror = function () { updatefb.innerText = 'Upload failed.'; };
	xhr.send(file);
	updatefb.innerText = 'Uploading...';
}

window.onresize = resizeContent;
function loadFirmwareVersion() {
	fetch('/version')
		.then(function (response) {
			if (!response.ok) throw new Error('HTTP ' + response.status);
			return response.text();
		})
		.then(function (version) {
			document.getElementById('firmwareVersion').textContent = version.trim();
		})
		.catch(function () {
			document.getElementById('firmwareVersion').textContent = 'Version unavailable';
		});
}
function printList() {
	var html = "<html>";
	id = 0;
	html += "</html>";
	html += "<h1>KaraDio Stations list</h1><br/><hr><br/>";
	for (id; id < maxStation; id++) {
		idstr = id.toString();
		if (localStorage.getItem(idstr) != null) {
			try {
				arr = JSON.parse(localStorage.getItem(idstr));
			} catch (e) { console.log("error" + e); }
			if (arr["Name"].length > 0) {
				html += idstr + "&nbsp;&nbsp;" + arr["Name"] + "<br/>";
			}
		}
	}
	var printWin = window.open('', '', 'left=0,top=0,width=1,height=1,toolbar=0,scrollbars=0,status  =0');
	printWin.document.write(html);
	printWin.document.close();
	printWin.focus();
	printWin.print();
	printWin.close();
}
function parseStationUrlParts(rawUrl) {
	var a = document.createElement('a');
	rawUrl = (rawUrl || '').trim();
	if (!/^https?:\/\//i.test(rawUrl)) rawUrl = 'http://' + rawUrl;
	a.href = rawUrl;
	var host = (a.protocol === 'https:' ? 'https://' : '') + a.hostname;
	if (!a.hostname || (a.protocol !== 'http:' && a.protocol !== 'https:'))
		return null;
	var port = a.port || (a.protocol === 'https:' ? '443' : '80');
	var path = (a.pathname || '/') + (a.search || '') + (a.hash || '');
	return { host: host, port: port, path: path };
}

function appendRawStationObj(obj) {
	if (!obj || !obj.URL || obj.URL.trim().length === 0) return false;
	var cleanObj = {
		"Name": (obj.Name || "Imported").toString(),
		"URL": obj.URL.toString(),
		"File": (obj.File || "/").toString(),
		"Port": (obj.Port || "80").toString(),
		"ovol": (obj.ovol || "0").toString()
	};
	for (var i = 0; i < maxStation; i++) {
		var existing = localStorage.getItem(i.toString());
		var isEmpty = !existing;
		if (!isEmpty) {
			try {
				var parsed = JSON.parse(existing);
				if (!parsed || !parsed.URL || parsed.URL.length === 0) isEmpty = true;
			} catch (e) { isEmpty = true; }
		}
		if (isEmpty) {
			localStorage.setItem(i.toString(), JSON.stringify(cleanObj));
			return true;
		}
	}
	return false;
}

function importPlaylistFile() {
	var fileInput = document.getElementById('plImportFile');
	var status = document.getElementById('plImportStatus');
	if (!fileInput.files || !fileInput.files.length) {
		status.textContent = 'Select a file first.';
		return;
	}
	var reader = new FileReader();
	reader.onload = function (e) {
		var lines = e.target.result.split(/\r?\n/);
		var added = 0, pendingName = '', plsTitles = {}, plsFiles = {};

		for (var i = 0; i < lines.length; i++) {
			var line = lines[i].trim();
			if (!line) continue;

			if (line.charAt(0) === '{') {
				try {
					var obj = JSON.parse(line);
					if (appendRawStationObj(obj)) added++;
				} catch (err) { console.log("JSON line parse error: " + err); }
			} else if (line.indexOf('#EXTINF:') === 0) {
				var comma = line.indexOf(',');
				pendingName = comma !== -1 ? line.substring(comma + 1).trim() : '';
			} else if (/^Title(\d+)=(.+)/i.test(line)) {
				var mT = line.match(/^Title(\d+)=(.+)/i);
				plsTitles[mT[1]] = mT[2].trim();
			} else if (/^File(\d+)=(.+)/i.test(line)) {
				var mF = line.match(/^File(\d+)=(.+)/i);
				plsFiles[mF[1]] = mF[2].trim();
			} else if (line.charAt(0) !== '#' && line.charAt(0) !== '[') {
				if (/^https?:\/\//i.test(line)) {
					if (appendStationToLocal(pendingName || line, line, 0)) added++;
					pendingName = '';
				}
			}
		}

		for (var k in plsFiles) {
			if (appendStationToLocal(plsTitles[k] || plsFiles[k], plsFiles[k], 0)) added++;
		}

		if (added > 0) {
			stchanged = true;
			document.getElementById('stsave').disabled = false;
			if (typeof loadStations === 'function') loadStations();
			if (typeof loadStationsList === 'function') loadStationsList(maxStation);
			if (typeof setMainHeight === 'function') setMainHeight('tab-content2');
		}
		status.textContent = 'Added ' + added + ' stations (click "Save the list" to write to ESP32).';
	};
	reader.onerror = function () {
		status.textContent = 'Could not read the selected file.';
	};
	reader.readAsText(fileInput.files[0]);
}

function appendStationToLocal(name, rawUrl, ovol) {
  var cleanName = (name || 'Imported').replace(/["\\]/g, ' ').trim().substring(0, 32);
  var p = parseStationUrlParts(rawUrl);
  if (!p || p.host.length > 72 || p.path.length > 115) return false;
  var obj = {
    "Name": cleanName,
    "URL": p.host,
    "File": p.path,
    "Port": p.port.toString(),
    "ovol": (ovol || 0).toString()
  };
  for (var i = 0; i < maxStation; i++) {
    var existing = localStorage.getItem(i.toString());
    var isEmpty = !existing;
    if (!isEmpty) {
      try {
        var parsed = JSON.parse(existing);
        if (!parsed || !parsed.URL || parsed.URL.length === 0) isEmpty = true;
      } catch (e) { isEmpty = true; }
    }
    if (isEmpty) {
      localStorage.setItem(i.toString(), JSON.stringify(obj));
      return true;
    }
  }
  return false;
}

// === 2. WYSZUKIWARKA RADIO-BROWSER ===
var rbLastResults = [];

function searchRadioBrowser() {
  var q = document.getElementById('rbQuery').value.trim();
  var cc = document.getElementById('rbCountry').value.trim().toUpperCase();
  var status = document.getElementById('rbStatus');
  var box = document.getElementById('rbResults');

  if (!q && !cc) {
    status.textContent = 'Enter a name or country code.';
    return;
  }

  status.textContent = 'Searching...';
  box.innerHTML = '';

  var apiUrl = 'https://all.api.radio-browser.info/json/stations/search?limit=50&hidebroken=true';
  if (q) apiUrl += '&name=' + encodeURIComponent(q);
  if (cc) apiUrl += '&countrycode=' + encodeURIComponent(cc);

  fetch(apiUrl)
    .then(function (r) {
      if (!r.ok) throw new Error('HTTP ' + r.status);
      return r.json();
    })
    .then(function (list) {
      rbLastResults = list || [];
      status.textContent = 'Found: ' + rbLastResults.length;
      if (!rbLastResults.length) return;

      var html = '<table style="width:100%; border-collapse:collapse; font-size:13px;">';
      for (var i = 0; i < rbLastResults.length; i++) {
        var st = rbLastResults[i];
        var streamUrl = st.url_resolved || st.url;
        var info = (st.codec || '') + (st.bitrate ? ' ' + st.bitrate + 'k' : '') + (st.countrycode ? ' [' + st.countrycode + ']' : '');
        html += '<tr style="border-bottom:1px solid #666;">' +
          '<td style="padding:4px;"><b>' + escapeHtml(st.name) + '</b> <small>(' + escapeHtml(info) + ')</small><br><small style="opacity:0.8;">' + escapeHtml(streamUrl) + '</small></td>' +
          '<td style="width:170px; text-align:right; white-space:nowrap; padding:4px;">' +
          '<input type="button" style="min-width:65px; margin-right:4px;" value="Instant" onclick="rbSendInstant(' + i + ')" />' +
          '<input type="button" style="min-width:65px;" value="+ Add" onclick="rbAddStation(' + i + ')" />' +
          '</td></tr>';
      }
      html += '</table>';
      box.innerHTML = html;
      if (typeof setMainHeight === 'function') setMainHeight('tab-content2');
    })
    .catch(function (err) {
      status.textContent = 'API error: ' + err;
    });
}

function escapeHtml(str) {
  return String(str || '').replace(/[&<>"']/g, function (m) {
    if (m === '&') return '&amp;';
    if (m === '<') return '&lt;';
    if (m === '>') return '&gt;';
    if (m === '"') return '&quot;';
    return '&#39;';
  });
}

function rbSendInstant(idx) {
  var st = rbLastResults[idx];
  if (!st) return;
  var streamUrl = st.url_resolved || st.url;
  document.getElementById('instant_URL').value = streamUrl;
  parseInstantURL();
  instantPlay();
  document.getElementById('rbStatus').textContent = 'Sent to Instant Play: ' + st.name;
}

function rbAddStation(idx) {
  var st = rbLastResults[idx];
  if (!st) return;
  var streamUrl = st.url_resolved || st.url;
  if (appendStationToLocal(st.name, streamUrl, 0)) {
    stchanged = true;
    document.getElementById('stsave').disabled = false;
    if (typeof loadStations === 'function') loadStations();
    if (typeof loadStationsList === 'function') loadStationsList(maxStation);
    if (typeof setMainHeight === 'function') setMainHeight('tab-content2');
    document.getElementById('rbStatus').textContent = 'Added: ' + st.name + ' (click "Save the list").';
  } else {
    document.getElementById('rbStatus').textContent = 'Station was not added: no free slot or URL/path is too long.';
  }
}
document.addEventListener("DOMContentLoaded", function () {
	document.getElementById("tab1").addEventListener("click", function () {
		if (stchanged) stChanged();
		refresh();
		curtab = "tab-content1";
		setMainHeight(curtab);
	});
	document.getElementById("tab2").addEventListener("click", function () {
		if (stchanged) stChanged();
		loadStations(/*1*/);
		curtab = "tab-content2";
		intervalid = window.setTimeout(setMainHeight, 5, curtab);
	});
	document.getElementById("tab3").addEventListener("click", function () {
		if (stchanged) stChanged();
		curtab = "tab-content3";
		wifi(0);
		hardware(0);
		// checkversion();
		document.getElementById('atzo').innerHTML = timezone(new Date().getTimezoneOffset());
		setMainHeight(curtab);
	});
	window.addEventListener("keydown", function (event) {
		if (event.defaultPrevented) {
			return;
		}
		if (event.ctrlKey) {
			switch (event.key) {
				case ' ':
					if (editPlaying) stopStation();
					else playStation();
					break;
				case "ArrowDown":
					nextStation();
					break;
				case "ArrowLeft":
					vol = parseInt(document.getElementById('vol_range').value);
					if (vol < 5) vol = 0;
					else vol = vol - 5;
					onRangeVolChange(vol, true);
					break;
				case "ArrowUp":
					prevStation();
					break;
				case "ArrowRight":
					vol = parseInt(document.getElementById('vol_range').value);
					if (vol > 249) vol = 254;
					else vol = vol + 5;
					onRangeVolChange(vol, true);
					break;
				default:
					return;
			}
			event.preventDefault();
		}
		if (curtab == "tab-content2") {
			ed = editPlaying;
			loadStations();
			editPlaying = ed;
		}
	}, true);

	if (intervalid != 0) window.clearTimeout(intervalid);
	intervalid = 0;
	if (timeid != 0) window.clearInterval(timeid);
	timeid = window.setInterval(dtime, 1000);
	if (window.location.hostname != "192.168.4.1")
		loadStationsList(maxStation);
	else document.getElementById("tab3").click();
	checkwebsocket();
	promptworking("");
	refresh();
	wifi(0);
	hardware(0);
	loadDisplayPalette();
	loadFirmwareVersion();
	autostart();
	atheme();
	// checkversion();
	setMainHeight(curtab);
});
