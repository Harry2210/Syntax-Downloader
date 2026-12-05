package com.syntaxdownloader.shared.storage

import androidx.datastore.core.DataStore
import com.syntaxdownloader.shared.util.ConfigBaseSettingsByJson
import com.syntaxdownloader.shared.util.proxy.IProxyStorage
import com.syntaxdownloader.shared.util.proxy.ProxyData

class ProxyDatastoreStorage(
    dataStore: DataStore<ProxyData>,
) : IProxyStorage, ConfigBaseSettingsByJson<ProxyData>(dataStore) {
    override val proxyDataFlow = data
}
