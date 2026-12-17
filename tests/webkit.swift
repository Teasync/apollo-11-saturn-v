// Exercise the real browser framework, including AVKit-backed media
// playback and WebGL. Only loads the local preview. No external requests.
import Foundation
import WebKit
#if os(macOS)
import AppKit
#else
import UIKit
#endif

@MainActor final class Probe : NSObject, WKNavigationDelegate, WKScriptMessageHandler {
    static var previewURL:URL {
        URL(string:ProcessInfo.processInfo.environment["SITE_URL"] ?? "http://127.0.0.1:8639/")!
    }
    var browser: WKWebView!
    var runURL: URL
    var mode: String
    var sustained:Bool{mode=="endurance" || mode=="power"}
    var done=false
    #if targetEnvironment(simulator)
    var transcript=""
    #endif
    func write(_ line:String){
        print(line)
        fflush(stdout)
        #if targetEnvironment(simulator)
        // simctl can lose the application's stdout when attached over
        // a pipe. Keep a second copy inside this test app's container.
        let docs=FileManager.default.urls(for:.documentDirectory,in:.userDomainMask)[0]
        transcript += line+"\n"
        try? transcript.write(to:docs.appendingPathComponent("FlightProbe-"+mode+".txt"),
                              atomically:true,encoding:.utf8)
        #endif
    }
    #if os(macOS)
    var window:NSWindow!
    #endif

    init(url:URL,mode:String) {
        precondition(url.host=="127.0.0.1"||url.host=="localhost")
        self.runURL=url
        self.mode=mode
        super.init()
    }
    func begin(_ bounds:CGRect) {
        write("Starting "+mode+" on "+runURL.absoluteString)
        // WebKit can report a fixed iOS version in the user agent.
        // Record the runtime of the process separately from that string.
        #if targetEnvironment(simulator)
        write("Simulator "+UIDevice.current.systemName+" "+UIDevice.current.systemVersion)
        #else
        write(ProcessInfo.processInfo.operatingSystemVersionString)
        #endif
        let config=WKWebViewConfiguration()
        config.websiteDataStore = .nonPersistent()
        if #available(macOS 14, iOS 17, *) {
            config.preferences.inactiveSchedulingPolicy = .none
        }
        config.mediaTypesRequiringUserActionForPlayback=[]
        #if os(iOS)
        config.allowsInlineMediaPlayback=true
        #endif
        let messenger=config.userContentController
        messenger.add(self,name:"test")
        var bootstrap="""
            globalThis.report = text => window.webkit.messageHandlers.test.postMessage(String(text));
            window.addEventListener('error',e=>report('Page error '+e.message+' on line '+e.lineno));
            window.addEventListener('unhandledrejection',e=>report('Promise '+String(e.reason)));
            let nativeError=console.error;
            console.error=(...args)=>{report('Error '+String(args.at(-1)).slice(0,630));nativeError(...args)};
            let nativeWarn=console.warn;
            console.warn=(...args)=>{report('Warning '+String(args[0]).slice(0,230));nativeWarn(...args)};
            """
        #if os(macOS)
        // macOS has no coarse pointer. Only override the two inputs to
        // the mobile texture selection. CSS remains desktop WebKit.
        if mode=="touch" || mode=="pace" || sustained {
            bootstrap += """
            Object.defineProperty(navigator,'maxTouchPoints',{value:5,configurable:true});
            const realMatch=matchMedia.bind(window);
            window.matchMedia=x=>x==='(pointer:coarse)' ? {matches:true} : realMatch(x);
            """
        }
        // Optional graphics correctness test on a locked Mac. A hidden
        // view cannot benchmark a display, but can still validate genuine
        // WebKit shader compilation, texture uploads and readbacks.
        if ProcessInfo.processInfo.environment["OFFSCREEN"]=="1" && !sustained && mode != "pace" {
            bootstrap += """
            if (document.hidden) {
                report('Offscreen functional check with synthetic timer');
                Object.defineProperty(document,'hidden',{value:false});
                window.requestAnimationFrame=f=>setTimeout(()=>f(performance.now()),17);
                window.cancelAnimationFrame=id=>clearTimeout(id);
            }
            """
        }
        #endif
        messenger.addUserScript(WKUserScript(source:bootstrap,injectionTime:.atDocumentStart,forMainFrameOnly:true))
        browser=WKWebView(frame:bounds,configuration:config)
        browser.navigationDelegate=self
        #if os(macOS)
        window=NSWindow(contentRect:bounds,styleMask:[.borderless],backing:.buffered,defer:false)
        window.ignoresMouseEvents=true
        window.isReleasedWhenClosed=false
        window.contentView=browser
        window.isOpaque=false
        window.backgroundColor = .clear
        window.alphaValue=0.025
        window.hasShadow=false
        // WKWebView suspends its rendering loop if the entire window is
        // occluded, even for a non-interactive test. Leave a narrow strip
        // on the display and keep the app inactive and click-through.
        window.setFrameOrigin(NSPoint(x:-bounds.width+12,y:25))
        window.orderFrontRegardless()
        #endif
        var route=runURL
        if mode == "watch" {route=URL(string:"?endToEnd",relativeTo:runURL)!.absoluteURL}
        else if sustained {route=URL(string:"flight.html?test&endurance="+mode,relativeTo:runURL)!.absoluteURL}
        else if mode=="pace" {route=URL(string:"flight.html?test&pace",relativeTo:runURL)!.absoluteURL}
        else if mode != "film" {route=URL(string:"flight.html?test",relativeTo:runURL)!.absoluteURL}
        browser.load(URLRequest(url:route))
        let timeout:Double=sustained ? 340 : (mode=="watch" ? 230 : 130)
        DispatchQueue.main.asyncAfter(deadline:.now()+timeout) {
            if !self.done{
                self.browser.evaluateJavaScript("""
                    JSON.stringify({ready:document.readyState,status:document.querySelector('#loading')?.innerText.slice(0,180),
                    video:document.querySelector('video')?.readyState,error:document.querySelector('video')?.error?.message,
                    visibility:document.visibilityState,frame:!!window.preview})
                    """){v,e in self.write(String(describing:v ?? "No page"));self.finish(2)}
            }
        }
    }
    func webView(_ w:WKWebView,didFail navigation:WKNavigation!,withError error:Error){
        write("Navigation failed "+error.localizedDescription);finish(3)
    }
    func webViewWebContentProcessDidTerminate(_ w:WKWebView){
        write("Process lost");finish(4)
    }
    func webView(_ w:WKWebView,didFinish navigation:WKNavigation!) {
        #if os(macOS)
        let path=URL(fileURLWithPath:"tests/probe.js")
        #else
        let path=Bundle.main.url(forResource:"probe",withExtension:"js")!
        #endif
        var source=try! String(contentsOf:path,encoding:.utf8)
        if sustained {
            let script=path.deletingLastPathComponent().appendingPathComponent("continuous.js")
            source=(try! String(contentsOf:script,encoding:.utf8))+"\n"+source
        }
        w.evaluateJavaScript(source) { _,error in
            if let err=error{self.write(err.localizedDescription);self.finish(5)}
        }
    }
    func userContentController(_ ref:WKUserContentController, didReceive message:WKScriptMessage){
        if let line=message.body as? String {
            write(line)
            if line=="PASS"{finish(0)}
            if line.hasPrefix("FAIL"){finish(6)}
        }
    }
    func finish(_ status:Int32){
        if done{return}
        done=true
        write("Exit \(status)")
        exit(status)
    }
}

#if os(macOS)
let app=NSApplication.shared
app.setActivationPolicy(.prohibited)
let mode=CommandLine.arguments.count>1 ? CommandLine.arguments[1]:"touch"
let check=Probe(url:Probe.previewURL,mode:mode)
check.begin(CGRect(x:0,y:0,width:390,height:844))
app.run()
#else
@MainActor final class AppDelegate:UIResponder,UIApplicationDelegate{
    func application(_ app:UIApplication,configurationForConnecting connecting:UISceneSession,
        options:UIScene.ConnectionOptions)->UISceneConfiguration{
        let config=UISceneConfiguration(name:"Preview",sessionRole:connecting.role)
        config.delegateClass=TestScene.self
        return config
    }
}
@MainActor final class TestScene:UIResponder,UIWindowSceneDelegate{
    var window:UIWindow?
    var check:Probe!
    func scene(_ scene:UIScene,willConnectTo session:UISceneSession,options:UIScene.ConnectionOptions){
        guard let scene=scene as? UIWindowScene else{return}
        // Keep the instrumented Simulator app visible throughout a full
        // flight. Standalone Safari and the website are unaffected.
        UIApplication.shared.isIdleTimerDisabled=true
        let modes=["endurance","power","pace","watch","film"]
        let mode=modes.first(where:CommandLine.arguments.contains) ?? "touch"
        let win=UIWindow(windowScene:scene)
        win.rootViewController=UIViewController()
        window=win
        check=Probe(url:Probe.previewURL,mode:mode)
        check.begin(win.bounds)
        win.rootViewController!.view=check.browser
        win.makeKeyAndVisible()
    }
}
UIApplicationMain(CommandLine.argc,CommandLine.unsafeArgv,nil,NSStringFromClass(AppDelegate.self))
#endif

