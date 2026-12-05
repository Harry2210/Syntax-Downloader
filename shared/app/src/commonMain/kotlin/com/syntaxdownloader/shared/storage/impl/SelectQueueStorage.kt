package com.syntaxdownloader.shared.storage.impl

import androidx.datastore.core.DataStore
import com.syntaxdownloader.shared.storage.ILastSavedLocationsStorage
import com.syntaxdownloader.shared.storage.ISelectQueueStorage
import com.syntaxdownloader.shared.storage.SelectQueueSettings
import com.syntaxdownloader.shared.util.ConfigBaseSettingsByJson
import kotlinx.coroutines.flow.MutableStateFlow

class SelectQueueStorage(
    dataStore: DataStore<SelectQueueSettings>
) : ConfigBaseSettingsByJson<SelectQueueSettings>(dataStore), ISelectQueueStorage {
    override val selectQueueSettings: MutableStateFlow<SelectQueueSettings> = data
}
