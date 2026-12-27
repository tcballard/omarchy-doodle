"""Loopback timing from local pointermove to a visible pixel in a second window."""

from verify import *
import statistics

with tempfile.TemporaryDirectory() as tmp, server(tmp) as url, sync_playwright() as p:
    b = launch(p, Path(tmp))
    h = page(b, 1600, 900, url)
    t = page(b, 1024, 768, url, True)
    wait(h, "connected")
    wait(t, "connected")
    t.evaluate(
        """()=>main.addEventListener('pointermove',()=>window.start=performance.timeOrigin+performance.now(),true)"""
    )
    finger = touch(t)
    r = t.locator("#ink").bounding_box()
    times = []
    for n in range(33):
        y = 100 + n * 24
        h.evaluate(
            """y=>{
          window.seen=0;
          function scan(){
            if(live.size&&ctx.getImageData(600,y,1,1).data[3]>0)
              window.seen=performance.timeOrigin+performance.now();
            else requestAnimationFrame(scan);
          }
          scan()
        }""",
            y,
        )
        Y = r["y"] + r["height"] * y / 1000
        finger("Start", (330, Y))
        finger("Move", (690, Y))
        wait(h, "window.seen>0")
        times.append(h.evaluate("window.seen") - t.evaluate("window.start"))
        finger("End")
        wait(h, "doc.index===" + str(n + 1))
    times = times[3:]
    assert len(times) == 30 and min(times) > 0
    print("30 strokes after 3 warmups, milliseconds")
    print(
        "median %.1f, p95 (nearest rank) %.1f, max %.1f"
        % (statistics.median(times), sorted(times)[28], max(times))
    )
    print(", ".join("%.1f" % x for x in times))
    b.close()
