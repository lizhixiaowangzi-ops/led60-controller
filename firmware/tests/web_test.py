"""Offline UI checks. Run with Python, Playwright and desktop Chrome."""
from pathlib import Path
from playwright.sync_api import sync_playwright

# 测试直接读取本地 HTML。串口和网络都使用模拟设备，不会操作实际灯带。
html = Path(__file__).resolve().parents[1] / "web/index.html"
with sync_playwright() as pw:
    browser = pw.chromium.launch(channel="chrome", headless=True)
    page = browser.new_page(viewport={"width":1280,"height":850})
    page.set_default_timeout(3500)
    errors, sent = [], []
    page.on("pageerror", lambda err: errors.append(str(err)))
    # 先验证离线预览，检查亮度缩放不改变速度和原始配色。
    page.goto(html.as_uri())
    assert page.locator("#usb").is_visible()
    assert page.locator("#apply").is_disabled()
    page.select_option("#effect",index=1)
    assert page.evaluate("command()") == "fx1 1 35 0 8 6"
    page.fill("#brightness","50")
    assert page.evaluate("command()") == "fx1 1 35 0 4 3"
    page.fill("#brightness","0")
    assert page.evaluate("command()") == "fx1 1 35 0 0 0"
    page.fill("#brightness","100")
    assert page.evaluate("command()") == "fx1 1 35 0 8 6"
    # 用浏览器数据流模拟 USB 串口，记录发送的命令并注入一行状态回复。
    page.evaluate("""() => {
      window.tx=[];
      const mock={
        open:async opts=>{window.baud=opts.baudRate},close:async()=>{},
        readable:new ReadableStream({start(c){window.rx=c}}),
        writable:new WritableStream({write(data){tx.push(new TextDecoder().decode(data))}})
      };
      Object.defineProperty(navigator,'serial',{value:{requestPort:async()=>mock}});
    }""")
    page.click("#usb")
    page.click("#status")
    page.evaluate(r"""rx.enqueue(new TextEncoder().encode("READY ARM_OK=1 ADC=28mV I=100mA fault=0\n"))""")
    page.wait_for_function("document.querySelector('#ma').textContent==='100 mA'")
    page.fill("#ssid","My test")
    page.fill("#pass","12345678")
    page.click("#join button")
    assert page.evaluate("baud") == 115200
    assert page.evaluate("tx") == ["status\n","wifi My test|12345678\n"]
    assert "12345678" not in page.inner_text("#log")
    page.click("#usb")
    page.locator("#tabs button").nth(2).click()
    assert page.locator("#levels label:visible").count()==7
    for slider in page.locator("#levels input").all():
        slider.fill("32")
    page.fill("#brightness","25")
    assert page.evaluate("command()") == "pwm 8 8 8 8 8 8 8"
    # 拦截测试页面的所有请求，模拟局域网口令校验、设备设置和命令入队结果。
    def respond(route):
        req=route.request
        if req.url.endswith("/"):
            route.fulfill(path=str(html),content_type="text/html")
        elif req.headers.get("x-led60")!="test":
            route.fulfill(status=401)
        elif req.url.endswith("/status"):
            route.fulfill(json=dict(mode="READY",ma=100,ok=1,mv=28,fault=0,epoch=3,
                net="LAN",count=[30,30],pwm=[1]*7,pix1=[1,2,3,0,0],pix2=[0,8,0,2,55],
                events=[[1,"READY"]]))
        else:
            sent.append(req.post_data)
            route.fulfill(status=202,body="queued")
    page.route("**/*",respond)
    page.goto("http://led60.test/")
    page.fill("#key","test")
    page.click("#login button")
    page.wait_for_selector("#apply:enabled")
    page.fill("#brightness","0")
    assert page.evaluate("command()") == "pix1 0 0 0"
    page.locator("#tabs button").nth(1).click()
    assert page.input_value("#brightness")=="100"
    page.fill("#brightness","50")
    page.click("#apply")
    page.wait_for_function("document.querySelector('#log').textContent.includes('排队')")
    page.click("#stop")
    page.wait_for_timeout(200)
    assert sent==["fx2 2 55 0 4 0","off"],sent
    # 缩小到手机宽度，确认布局没有横向溢出。
    page.set_viewport_size({"width":375,"height":812})
    assert page.evaluate("document.documentElement.scrollWidth<=innerWidth")
    assert not errors,errors
    print("PASS: preview, simulated UART, LAN login, effects, off, mobile width")
    browser.close()
