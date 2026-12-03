// KicksMachine site: procedural kick drawing. No audio, no dependencies.
(function () {
  "use strict";

  var reduceMotion = window.matchMedia && window.matchMedia("(prefers-reduced-motion: reduce)").matches;

  // One kick: sine with an exponential pitch sweep, driven into a soft clipper,
  // with a short click at the start and an amplitude envelope that holds then decays.
  function kickSample(t, total) {
    var f0 = 420, f1 = 46, tau = 0.045;            // Hz, Hz, seconds
    var phase = 2 * Math.PI * (f1 * t + (f0 - f1) * tau * (1 - Math.exp(-t / tau)));
    var hold = 0.55 * total;
    var amp = t < hold ? 1 : Math.exp(-(t - hold) / (0.09 * total));
    var drive = 3.2;
    var y = Math.tanh(drive * Math.sin(phase)) / Math.tanh(drive);
    var click = t < 0.004 ? (1 - t / 0.004) * 0.6 : 0;
    return Math.max(-1, Math.min(1, amp * y + click));
  }

  function pitchAt(t) {
    var f0 = 420, f1 = 46, tau = 0.045;
    return f1 + (f0 - f1) * Math.exp(-t / tau);
  }

  // Hero canvas.
  var canvas = document.getElementById("kick");
  if (canvas && canvas.getContext) {
    var ctx = canvas.getContext("2d");
    var dur = 0.42;                                // seconds shown (one beat near 143 BPM)
    var W, H, dpr;

    function resize() {
      dpr = Math.min(window.devicePixelRatio || 1, 2);
      var r = canvas.getBoundingClientRect();
      W = Math.max(300, Math.round(r.width));
      H = Math.round(W * 9 / 16);
      canvas.width = W * dpr;
      canvas.height = H * dpr;
      ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    }

    function draw(progress) {
      ctx.clearRect(0, 0, W, H);
      var mid = H * 0.56, amp = H * 0.34;

      // Grid.
      ctx.strokeStyle = "rgba(255,255,255,0.07)";
      ctx.lineWidth = 1;
      for (var gx = 0; gx <= 8; gx++) {
        var x = Math.round(gx * W / 8) + 0.5;
        ctx.beginPath(); ctx.moveTo(x, 0); ctx.lineTo(x, H); ctx.stroke();
      }
      ctx.beginPath(); ctx.moveTo(0, mid + 0.5); ctx.lineTo(W, mid + 0.5); ctx.stroke();

      // Waveform, sampled densely, drawn up to the playhead.
      var n = Math.floor(W * 3);
      var upto = Math.floor(n * progress);
      ctx.strokeStyle = "rgba(255,255,255,0.9)";
      ctx.lineWidth = 1.4;
      ctx.beginPath();
      for (var i = 0; i <= upto; i++) {
        var t = (i / n) * dur;
        var px = (i / n) * W;
        var py = mid - kickSample(t, dur) * amp;
        if (i === 0) ctx.moveTo(px, py); else ctx.lineTo(px, py);
      }
      ctx.stroke();

      // Pitch curve (log scale) in orange, over the full length.
      ctx.strokeStyle = "#ff6e00";
      ctx.lineWidth = 3;
      ctx.lineJoin = "round";
      ctx.beginPath();
      var lo = Math.log(40), hi = Math.log(460);
      for (var j = 0; j <= 200; j++) {
        var tt = (j / 200) * dur;
        var yy = H * 0.08 + (1 - (Math.log(pitchAt(tt)) - lo) / (hi - lo)) * H * 0.8;
        var xx = (j / 200) * W;
        if (j === 0) ctx.moveTo(xx, yy); else ctx.lineTo(xx, yy);
      }
      ctx.stroke();

      // Playhead.
      if (progress < 1) {
        var ph = progress * W;
        ctx.fillStyle = "#ffe135";
        ctx.fillRect(ph - 1, 0, 2, H);
      }

      // Labels.
      ctx.fillStyle = "rgba(255,255,255,0.6)";
      ctx.font = "600 12px ui-monospace, Consolas, monospace";
      ctx.fillText("PITCH", 10, H * 0.08 - 2 > 12 ? H * 0.08 - 2 : 14);
      ctx.fillText("0 ms", 10, H - 10);
      ctx.fillText(Math.round(dur * 1000) + " ms", W - 56, H - 10);
    }

    resize();
    window.addEventListener("resize", function () { resize(); if (reduceMotion || !running) draw(1); });

    var running = false;
    if (reduceMotion) {
      draw(1);
    } else {
      running = true;
      var start = null, cycle = 2400, sweep = 1100; // ms per loop, ms to draw the kick
      var visible = true;
      document.addEventListener("visibilitychange", function () { visible = !document.hidden; if (visible) requestAnimationFrame(loop); });
      function loop(ts) {
        if (!visible) return;
        if (start === null) start = ts;
        var e = (ts - start) % cycle;
        draw(Math.min(1, e / sweep));
        requestAnimationFrame(loop);
      }
      requestAnimationFrame(loop);
    }
  }

  // Waveform in the planned layout illustration.
  var mock = document.getElementById("mockwave");
  if (mock) {
    var d = "", N = 600;
    for (var k = 0; k <= N; k++) {
      var tk = (k / N) * 0.42;
      d += (k ? "L" : "M") + (k / N * 400).toFixed(1) + " " + (60 - kickSample(tk, 0.42) * 48).toFixed(1);
    }
    mock.setAttribute("d", d);
  }
})();
