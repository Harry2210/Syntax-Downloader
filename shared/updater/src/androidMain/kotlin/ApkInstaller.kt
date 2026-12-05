import com.syntaxdownloader.updateapplier.UpdateInstaller
import com.syntaxdownloader.util.osfileutil.FileUtils
import java.io.File

class ApkInstaller(
    private val apkFile: File,
) : UpdateInstaller {
    override fun installUpdate() {
        FileUtils.openFile(apkFile)
    }
}
