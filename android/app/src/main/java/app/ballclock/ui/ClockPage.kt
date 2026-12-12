package app.ballclock.ui

import android.annotation.SuppressLint
import android.content.Context
import android.webkit.WebChromeClient
import android.webkit.WebResourceRequest
import android.webkit.WebView
import android.webkit.WebViewClient
import androidx.webkit.WebViewAssetLoader
import app.ballclock.bridge.PageBridge
import kotlinx.coroutines.CoroutineScope

private const val HOST = "appassets.androidplatform.net"

/** The clock's settings page, from inside the APK. */
@SuppressLint("SetJavaScriptEnabled", "JavascriptInterface")
fun clockPage(context: Context, scope: CoroutineScope, onUpdate: () -> Unit): WebView {
    val assets = WebViewAssetLoader.Builder().addPathHandler("/", WebViewAssetLoader.AssetsPathHandler(context)).build()
    return WebView(context).apply {
        setBackgroundColor(context.getColor(app.ballclock.R.color.background))
        settings.javaScriptEnabled = true
        settings.domStorageEnabled = true
        settings.allowFileAccess = false
        settings.allowContentAccess = false
        webChromeClient = WebChromeClient()  // for the page's confirm() dialogs
        webViewClient = object : WebViewClient() {
            override fun shouldInterceptRequest(view: WebView, request: WebResourceRequest) =
                assets.shouldInterceptRequest(request.url)
            // the bridge is for our own page only: nothing else is ever opened here
            override fun shouldOverrideUrlLoading(view: WebView, request: WebResourceRequest) = request.url.host != HOST
        }
        addJavascriptInterface(PageBridge(this, scope, onUpdate), "BallClockApp")
        loadUrl("https://$HOST/page/index.html")
    }
}
