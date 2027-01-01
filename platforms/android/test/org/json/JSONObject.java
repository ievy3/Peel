// SPDX-License-Identifier: GPL-3.0-or-later
package org.json;

import java.util.HashMap;
import java.util.Map;

/** Only for the test on a PC: the few calls that UpdateCheck makes, android.jar has no code for them. */
public class JSONObject {
    final Map<String, Object> all = new HashMap<>();
    public String optString(String k) { Object v = all.get(k); return v == null ? "" : v.toString(); }
    public boolean optBoolean(String k) { return Boolean.TRUE.equals(all.get(k)); }
    public long optLong(String k) { Object v = all.get(k); return v instanceof Double ? ((Double) v).longValue() : 0; }
    public JSONArray optJSONArray(String k) { Object v = all.get(k); return v instanceof JSONArray ? (JSONArray) v : null; }
}
