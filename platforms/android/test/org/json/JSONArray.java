// SPDX-License-Identifier: GPL-3.0-or-later
package org.json;

import java.util.ArrayList;
import java.util.List;

/** See JSONObject. */
public class JSONArray {
    private final List<Object> all = new ArrayList<>();
    private String s;
    private int at;
    private JSONArray() {}
    public JSONArray(String text) throws JSONException {
        s = text;
        Object v = value();
        if (!(v instanceof JSONArray)) throw new JSONException("not a list");
        all.addAll(((JSONArray) v).all);
    }
    public int length() { return all.size(); }
    public JSONObject getJSONObject(int i) throws JSONException {
        if (all.get(i) instanceof JSONObject) return (JSONObject) all.get(i);
        throw new JSONException("not an object");
    }

    private char next() throws JSONException {
        while (at < s.length() && s.charAt(at) <= ' ') at++;
        if (at == s.length()) throw new JSONException("too short");
        return s.charAt(at++);
    }
    private void want(char c) throws JSONException { if (next() != c) throw new JSONException("no " + c + " before " + at); }
    private Object value() throws JSONException {
        char c = next();
        if (c == '"') return string();
        if (c == '[' || c == '{') {
            JSONArray list = new JSONArray();
            JSONObject object = new JSONObject();
            final char end = c == '[' ? ']' : '}';
            if (next() == end) return c == '[' ? list : object;
            at--;
            while (true) {
                if (c == '[') list.all.add(value());
                else { want('"'); String k = string(); want(':'); object.all.put(k, value()); }
                char d = next();
                if (d == end) return c == '[' ? list : object;
                if (d != ',') throw new JSONException("no comma before " + at);
            }
        }
        int from = at - 1;
        while (at < s.length() && ",]} \r\n\t".indexOf(s.charAt(at)) < 0) at++;
        String word = s.substring(from, at);
        if (word.equals("null")) return null;
        if (word.equals("true") || word.equals("false")) return word.equals("true");
        try { return Double.valueOf(word); } catch (NumberFormatException e) { throw new JSONException(word); }
    }
    private String string() throws JSONException {
        StringBuilder b = new StringBuilder();
        for (char c; at < s.length(); ) {
            if ((c = s.charAt(at++)) == '"') return b.toString();
            if (c == '\\') {
                if ((c = s.charAt(at++)) == 'u') { b.append((char) Integer.parseInt(s.substring(at, at + 4), 16)); at += 4; continue; }
                if (c == 'n') c = '\n'; else if (c == 'r') c = '\r'; else if (c == 't') c = '\t';
            }
            b.append(c);
        }
        throw new JSONException("no end of a string");
    }
}
