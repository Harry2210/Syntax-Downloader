package com.syntaxdownloader.shared.util.ui.icon

import com.syntaxdownloader.resources.icons.SDMIcons
import com.syntaxdownloader.resources.icons.*
import com.syntaxdownloader.shared.util.ui.BaseMyColors
import com.syntaxdownloader.util.compose.IconSource

object MyIcons : BaseMyColors() {
    override val appIcon = SDMIcons.AppIcon.asIconSource("appIcon", false)

    override val settings = SDMIcons.Settings.asIconSource("settings")
    override val flag = SDMIcons.Flag.asIconSource("flag")
    override val fast = SDMIcons.Fast.asIconSource("fast")
    override val flashlight = fast
    override val search = SDMIcons.Search.asIconSource("search")
    override val info = SDMIcons.Info.asIconSource("info")
    override val check = SDMIcons.Check.asIconSource("check")
    override val link = SDMIcons.AddLink.asIconSource("link")
    override val download = SDMIcons.DownSpeed.asIconSource("download")
    override val permission = SDMIcons.Permission.asIconSource("permission")

    override val windowMinimize = SDMIcons.WindowMinimize.asIconSource("windowMinimize")
    override val windowFloating = SDMIcons.WindowFloating.asIconSource("windowFloating")
    override val windowMaximize = SDMIcons.WindowMaximize.asIconSource("windowMaximize")
    override val windowClose = SDMIcons.WindowClose.asIconSource("windowClose")

    override val exit = SDMIcons.Exit.asIconSource("exit")
    override val edit = SDMIcons.Edit.asIconSource("edit")
    override val undo = SDMIcons.Undo.asIconSource("undo")

    override val openSource = SDMIcons.OpenSource.asIconSource("openSource")
    override val telegram = SDMIcons.Telegram.asIconSource("telegram", false)
    override val speaker = SDMIcons.Speaker.asIconSource("speaker")
    override val group = SDMIcons.Group.asIconSource("group")

    override val browserMozillaFirefox = SDMIcons.BrowserMozillaFirefox.asIconSource("browserMozillaFirefox", false)
    override val browserGoogleChrome = SDMIcons.BrowserGoogleChrome.asIconSource("browserGoogleChrome", false)
    override val browserMicrosoftEdge = SDMIcons.BrowserMicrosoftEdge.asIconSource("browserMicrosoftEdge", false)
    override val browserOpera = SDMIcons.BrowserOpera.asIconSource("browserOpera", false)

    override val next = SDMIcons.Next.asIconSource("next")
    override val back = SDMIcons.Back.asIconSource("back")
    override val up = SDMIcons.Up.asIconSource("up")
    override val down = SDMIcons.Down.asIconSource("down")

    override val activeCount = SDMIcons.List.asIconSource("activeCount")
    override val speed = SDMIcons.DownSpeed.asIconSource("speed")

    override val resume = SDMIcons.Resume.asIconSource("resume")
    override val pause = SDMIcons.Pause.asIconSource("pause")
    override val stop = SDMIcons.Stop.asIconSource("stop")

    override val queue = SDMIcons.Queue.asIconSource("queue")
    override val queueStart = SDMIcons.QueueStart.asIconSource("queueStart")
    override val queueStop = SDMIcons.QueueStop.asIconSource("queueStop")

    override val remove = SDMIcons.Delete.asIconSource("remove")
    override val clear = SDMIcons.Clear.asIconSource("clear")
    override val add = SDMIcons.Plus.asIconSource("add")
    override val minus = SDMIcons.Minus.asIconSource("minus")
    override val paste = SDMIcons.Clipboard.asIconSource("paste")

    override val copy = SDMIcons.Copy.asIconSource("copy")
    override val refresh = SDMIcons.Refresh.asIconSource("refresh")
    override val editFolder = SDMIcons.Folder.asIconSource("editFolder")

    override val share = SDMIcons.Share.asIconSource("share")
    override val file = SDMIcons.File.asIconSource("file")
    override val folder = SDMIcons.Folder.asIconSource("folder")
    override val folderFinished = SDMIcons.FolderFinished.asIconSource("folderFinished")
    override val folderUnfinished = SDMIcons.FolderUnfinished.asIconSource("folderUnfinished")

    override val fileOpen = file
    override val folderOpen = folder
    override val pictureFile = SDMIcons.FilePicture.asIconSource("pictureFile")
    override val musicFile = SDMIcons.FileMusic.asIconSource("musicFile")
    override val zipFile = SDMIcons.FileZip.asIconSource("zipFile")
    override val videoFile = SDMIcons.FileVideo.asIconSource("videoFile")
    override val applicationFile = SDMIcons.FileApplication.asIconSource("applicationFile")
    override val documentFile = SDMIcons.FileDocument.asIconSource("documentFile")
    override val otherFile = SDMIcons.FileUnknown.asIconSource("otherFile")

    override val lock = SDMIcons.Lock.asIconSource("lock")
    override val question = SDMIcons.QuestionMark.asIconSource("question")

    override val grip = SDMIcons.Grip.asIconSource("grip")
    override val sortUp = SDMIcons.Sort123.asIconSource("sortUp")
    override val sortDown = SDMIcons.Sort321.asIconSource("sortDown")
    override val verticalDirection = SDMIcons.VerticalDirection.asIconSource("verticalDirection")

    override val browserIntegration = SDMIcons.Earth.asIconSource("browserIntegration")
    override val appearance = SDMIcons.Colors.asIconSource("appearance")
    override val downloadEngine = SDMIcons.DownSpeed.asIconSource("downloadEngine")
    override val network = SDMIcons.Network.asIconSource("network")
    override val language = SDMIcons.Language.asIconSource("language")

    override val externalLink = SDMIcons.ExternalLink.asIconSource("externalLink")
    override val earth = SDMIcons.Earth.asIconSource("earth")
    override val hearth = SDMIcons.Hearth.asIconSource("hearth")
    override val dragAndDrop = SDMIcons.DragAndDrop.asIconSource("dragAndDrop")


    override val selectAll = SDMIcons.SelectAll.asIconSource("selectAll")
    override val selectInside = SDMIcons.SelectInside.asIconSource("selectInside")
    override val selectInvert = SDMIcons.SelectInvert.asIconSource("selectInvert")

    override val menu = SDMIcons.Menu.asIconSource("menu")

    override val close: IconSource = SDMIcons.Clear.asIconSource("close")

    override val data: IconSource = SDMIcons.Data.asIconSource("data")
    override val alphabet: IconSource = SDMIcons.Alphabet.asIconSource("alphabet")
    override val clock: IconSource = SDMIcons.Clock.asIconSource("clock")
    override val qrCode = applicationFile
}
