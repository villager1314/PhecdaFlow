package io.villager1314.phecdaflow

import android.app.ActivityManager
import android.content.ClipData
import android.content.ClipboardManager
import android.content.Context
import android.os.Build
import android.os.Bundle
import android.widget.Toast
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.compose.foundation.*
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Home
import androidx.compose.material.icons.filled.Info
import androidx.compose.material.icons.filled.Refresh
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

private object Probe {
    external fun test(device: String, op: Int, format: Int): String
    external fun scan(): String
    fun read(): String = try {
        System.loadLibrary("phecda")
        scan()
    } catch (error: LinkageError) {
        "NNAPI 加载失败 · ${error.message}"
    }
}

private val violet = Color(0xFFC1B6FF)
private val muted = Color(0xFFB3B6CC)
private val ink = Color(0xFF10111B)
private val panel = Color(0xFF1C1E2C)

class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()
        setContent {
            MaterialTheme(colorScheme = darkColorScheme(primary = violet, background = ink, surface = panel)) {
                Surface(color = ink) { Dashboard() }
            }
        }
    }
}

@Composable
private fun Dashboard() {
    val context = LocalContext.current
    var page by rememberSaveable { mutableIntStateOf(0) }
    var revision by remember { mutableIntStateOf(0) }
    var result by remember { mutableStateOf<String?>(null) }
    var memory by remember { mutableStateOf("") }
    LaunchedEffect(revision) {
        val info = ActivityManager.MemoryInfo()
        context.getSystemService(ActivityManager::class.java).getMemoryInfo(info)
        memory = "%.1f / %.1f GiB 可用".format(info.availMem / 1073741824.0, info.totalMem / 1073741824.0)
        result = withContext(Dispatchers.IO) { Probe.read() }
    }
    val device = "${Build.MANUFACTURER} ${Build.MODEL}\n${Build.SOC_MANUFACTURER} · ${Build.SOC_MODEL}\nAndroid ${Build.VERSION.RELEASE} · API ${Build.VERSION.SDK_INT}\n$memory"
    val scope = rememberCoroutineScope()
    val targets = remember(result) {
        result.orEmpty().lines().filter { it.startsWith("Accelerator  /  ") }
            .map { it.removePrefix("Accelerator  /  ") }.distinct()
    }
    var selected by remember { mutableStateOf<String?>(null) }
    var busy by remember { mutableStateOf(false) }
    var stop by remember { mutableStateOf(false) }
    var status by remember { mutableStateOf("尚未测试") }
    var report by remember { mutableStateOf("") }
    var exporting by remember { mutableStateOf(false) }
    var exportMessage by remember { mutableStateOf("") }
    val pages = listOf("概览" to Icons.Default.Home, "诊断" to Icons.Default.Info)
    BoxWithConstraints(Modifier.fillMaxSize().safeDrawingPadding()) {
        val wide = maxWidth >= 720.dp
        Row {
            if (wide) NavigationRail(containerColor = ink) {
                Spacer(Modifier.height(32.dp))
                pages.forEachIndexed { i, (title, icon) ->
                    NavigationRailItem(page == i, { page = i }, { Icon(icon, null) }, label = { Text(title) })
                }
            }
            Column(Modifier.fillMaxSize()) {
                Column(Modifier.weight(1f).fillMaxWidth().verticalScroll(if (page == 0) rememberScrollState() else rememberScrollState())
                    .padding(if (wide) 32.dp else 20.dp), verticalArrangement = Arrangement.spacedBy(16.dp)) {
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Text(androidx.compose.ui.res.stringResource(R.string.app_name), style = MaterialTheme.typography.headlineMedium, fontWeight = FontWeight.Bold)
                        Spacer(Modifier.weight(1f))
                        Text("v0.2.1", color = muted)
                    }
                    val data = result
                    if (page == 0) {
                        Banner()
                        val count = data?.lines()?.count { it.startsWith("Accelerator  /") }
                        val summary = when {
                            data == null -> "正在读取驱动…"
                            data.startsWith("NNAPI") -> "检测失败，请查看诊断"
                            else -> "NNAPI 加速器  ·  $count"
                        }
                        if (wide) Row(horizontalArrangement = Arrangement.spacedBy(16.dp)) {
                            Panel("当前设备", device, Modifier.weight(1f))
                            Panel("计算后端", "$summary\n$status", Modifier.weight(1f)) {
                                TextButton({ page = 1 }) { Text("查看驱动详情  →") }
                            }
                        } else {
                            Panel("当前设备", device)
                            Panel("计算后端", "$summary\n$status") {
                                TextButton({ page = 1 }) { Text("查看驱动详情  →") }
                            }
                        }
                    } else {
                        Panel("指定设备推理", status) {
                            Text("每个接口 27 项 · FP32 / FP16 / INT8", color = muted)
                            Row(Modifier.horizontalScroll(rememberScrollState()),
                                horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                                FilterChip(selected == null, { selected = null }, { Text("全部") }, enabled = !busy)
                                targets.forEach { name ->
                                    FilterChip(selected == name, { selected = name }, { Text(name) }, enabled = !busy)
                                }
                            }
                            if (busy) {
                                LinearProgressIndicator(Modifier.fillMaxWidth())
                                OutlinedButton({ stop = true }, enabled = !stop) {
                                    Text(if (stop) "当前项完成后停止" else "停止测试")
                                }
                            } else {
                                Button(enabled = targets.isNotEmpty(), onClick = {
                                    val devices = targets.filter { selected == null || selected == it }
                                    val operations = listOf("ADD", "MUL", "CONV_2D", "FULLY_CONNECTED",
                                        "BATCH_MATMUL", "SOFTMAX", "RESHAPE", "TRANSPOSE", "LOGISTIC")
                                    val formats = listOf("FP32", "FP16", "INT8")
                                    val total = devices.size * operations.size * formats.size
                                    busy = true
                                    stop = false
                                    report = "NNAPI single-device | times in ms | avg5 excludes first run"
                                    scope.launch {
                                        var done = 0
                                        var passed = 0
                                        var unsupported = 0
                                        try {
                                            cases@ for (name in devices) {
                                                report += "\n\n[$name]"
                                                for ((op, label) in operations.withIndex()) {
                                                    for ((fmt, precision) in formats.withIndex()) {
                                                        if (stop) break@cases
                                                        status = "${done+1}/$total · $name\n$label · $precision"
                                                        val line = withContext(Dispatchers.IO) {
                                                            Probe.test(name, op, fmt)
                                                        }
                                                        if (line.startsWith("PASS")) passed++
                                                        if (line == "UNSUPPORTED") unsupported++
                                                        report += "\n$label $precision $line"
                                                        done++
                                                    }
                                                }
                                            }
                                            val state = if (done == total) "已完成" else "已停止"
                                            status = "$state $done/$total · 通过 $passed · 不支持 $unsupported · 异常 ${done-passed-unsupported}"
                                        } catch (e: LinkageError) {
                                            status = "原生库调用失败 · ${e.message}"
                                        } finally {
                                            busy = false
                                        }
                                    }
                                }) { Text("开始测试") }
                            }
                            Text("每项仅交给一个加速器。小图耗时含驱动开销，不能代表视频生成速度。", color = muted)
                        }
                        val snapshot = "PhecdaFlow 0.2.1\n$device\n\n$data\n\n$status\n$report\n"
                        Panel("NNAPI 设备列表", data ?: "正在检测…") {
                            if (data == null) LinearProgressIndicator(Modifier.fillMaxWidth())
                            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                                Button({
                                    result = null
                                    selected = null
                                    report = ""
                                    status = "尚未测试"
                                    revision++
                                }, enabled = data != null && !busy) {
                                    Icon(Icons.Default.Refresh, null)
                                    Text("重新检测")
                                }
                                OutlinedButton({
                                    val clip = ClipData.newPlainText("PhecdaFlow", snapshot)
                                    context.getSystemService(ClipboardManager::class.java).setPrimaryClip(clip)
                                    if (Build.VERSION.SDK_INT < 33) Toast.makeText(context, "报告已复制", Toast.LENGTH_SHORT).show()
                                }, enabled = data != null) { Text("复制报告") }
                            }
                            Button(
                                modifier = Modifier.fillMaxWidth(),
                                enabled = data != null && !exporting,
                                onClick = {
                                    exporting = true
                                    exportMessage = ""
                                    scope.launch {
                                        try {
                                            val file = withContext(Dispatchers.IO) {
                                                exportReport(context.contentResolver, snapshot)
                                            }
                                            exportMessage = "已保存至 $file"
                                        } catch (e: kotlinx.coroutines.CancellationException) {
                                            throw e
                                        } catch (e: Exception) {
                                            exportMessage = "导出失败 · ${e.message ?: e.javaClass.simpleName}"
                                        } finally {
                                            exporting = false
                                        }
                                    }
                                }
                            ) {
                                Text(when {
                                    exporting -> "正在保存…"
                                    busy -> "导出当前进度到 Download"
                                    else -> "导出诊断报告到 Download"
                                })
                            }
                            if (exportMessage.isNotEmpty()) Text(exportMessage, color = muted)
                        }
                        if (report.isNotEmpty()) Panel("测试记录", report)
                        Panel("如何读报告", "Accelerator 表示驱动声明的专用加速器。FL 是 NNAPI 特性等级。设备列表无法确认视频模型能否在 NPU 上运行。\n\n若只看到 CPU，说明当前应用未通过 NNAPI 枚举到其他设备。")
                    }
                }
                if (!wide) NavigationBar(containerColor = panel, windowInsets = WindowInsets(0)) {
                    pages.forEachIndexed { i, (title, icon) ->
                        NavigationBarItem(page == i, { page = i }, { Icon(icon, null) }, label = { Text(title) })
                    }
                }
            }
        }
    }
}

@Composable
private fun Panel(title: String, body: String, modifier: Modifier = Modifier, actions: @Composable () -> Unit = {}) {
    Column(modifier.fillMaxWidth().background(panel, RoundedCornerShape(24.dp)).padding(20.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp)) {
        Text(title, color = violet, style = MaterialTheme.typography.titleMedium)
        Text(body, style = MaterialTheme.typography.bodyLarge)
        actions()
    }
}

@Composable
private fun Banner() {
    Box(Modifier.fillMaxWidth().background(Brush.linearGradient(listOf(Color(0xFF232849), Color(0xFF493481))),
        RoundedCornerShape(28.dp)).padding(24.dp)) {
        Canvas(Modifier.align(Alignment.TopEnd).fillMaxWidth(.34f).height(80.dp)) {
            val stars = listOf(.02f to .2f, .22f to .14f, .4f to .35f, .56f to .48f,
                .62f to .85f, .9f to .72f, .96f to .3f).map { Offset(it.first * size.width, it.second * size.height) }
            (stars + stars[3]).zipWithNext { a,b -> drawLine(violet.copy(alpha=.6f), a,b, 1.dp.toPx()) }
            stars.forEach { drawCircle(Color.White, 2.dp.toPx(), it) }
            drawCircle(violet.copy(alpha=.3f), 12.dp.toPx(), stars[2])
            drawCircle(Color(0xFF94FFF2), 4.dp.toPx(), stars[2])
        }
        Column {
            Text("设备预检", style = MaterialTheme.typography.headlineSmall, fontWeight = FontWeight.Bold)
            Spacer(Modifier.height(8.dp))
            Text("本地运行  ·  ARM64", color = violet)
            Spacer(Modifier.height(32.dp))
            Text("当前版本用于检查推理环境，尚未接入视频模型。", color = Color.White)
        }
    }
}
