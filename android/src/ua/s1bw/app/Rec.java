package ua.s1bw.app;

import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.*;
import java.util.zip.*;

/** One recording: a text file with a line for every reading, and its export for Excel. Knows nothing about Android, so it is tested on a PC. */
public class Rec {
    static final int GAP = 5000, SHEET = 1000000;                          // ms; rows in one sheet, Excel takes 1048576
    final File file;
    public String name;
    public long start, end;
    public int count;
    public double wh, max, cost;                                           // cost < 0: not known
    private double volts, wattsTime, time, lastKwh = Double.NaN, lastCost = Double.NaN;
    private Writer out;

    private Rec(File f) { file = f; }

    public static Rec create(File dir, String name, long now) throws IOException {
        dir.mkdirs();
        Rec r = new Rec(new File(dir, now + ".csv"));
        r.name = name.replace('\n', ' ').replace('\r', ' ').trim();
        r.start = r.end = now;
        r.out = new OutputStreamWriter(new FileOutputStream(r.file), StandardCharsets.UTF_8);
        r.out.write(r.name + "\n");
        r.out.flush();
        return r;
    }

    /** ms, V, A, W, Hz, power factor, kWh and money of the counter of the device; NaN: not known */
    public void add(long t, double... d) throws IOException {
        if (count > 0 && t <= end) return;                                  // the clock of the phone was moved back
        count(t, d);
        StringBuilder b = new StringBuilder().append(t);
        for (double x : d) { b.append(','); if (!Double.isNaN(x)) b.append(num(x)); }
        out.write(b.append('\n').toString());
        if (count % 5 == 0) out.flush();
    }

    // Between two readings the power is integrated, because the counter of the device moves only by 1 Wh; what was missed while the link was broken is taken from the counter
    private void count(long t, double[] d) {
        double w = d[2], kwh = d[5], c = d[6];
        if (count > 0) {
            long dt = t - end;
            if (dt <= GAP) { if (!Double.isNaN(w)) { wh += w * dt / 3600000; wattsTime += w * dt; time += dt; } }
            else if (kwh > lastKwh) wh += (kwh - lastKwh) * 1000;
        }
        if (c > lastCost) cost += c - lastCost;
        if (!Double.isNaN(c)) lastCost = c;
        if (!Double.isNaN(kwh)) lastKwh = kwh;
        if (w > max) max = w;
        end = t;
        count++;
    }

    public double average() { return time > 0 ? wattsTime / time : 0; }

    public void close() throws IOException { if (out != null) { out.close(); out = null; } }
    public void flush() throws IOException { if (out != null) out.flush(); }

    private interface Row { void row(long t, double[] d) throws IOException; }

    private static String read(File f, Row r) throws IOException {
        try (BufferedReader in = new BufferedReader(new InputStreamReader(new FileInputStream(f), StandardCharsets.UTF_8))) {
            String name = in.readLine(), s;
            while ((s = in.readLine()) != null) {
                String[] p = s.split(",", -1);
                if (p.length != 8) continue;                                // the last line can be cut
                try {
                    double[] d = new double[7];
                    for (int i = 0; i < 7; i++) d[i] = p[i + 1].isEmpty() ? Double.NaN : Double.parseDouble(p[i + 1]);
                    r.row(Long.parseLong(p[0]), d);
                } catch (NumberFormatException ignored) { }
            }
            return name == null ? "" : name;
        }
    }

    /** reads the whole file to know the sums */
    public static Rec open(File f) throws IOException {
        final Rec r = new Rec(f);
        r.start = r.end = Long.parseLong(f.getName().replace(".csv", ""));
        r.name = read(f, new Row() { public void row(long t, double[] d) { if (r.count == 0 || t > r.end) r.count(t, d); } });
        return r;
    }

    // ---- Excel
    static String num(double x) {
        String s = String.format(Locale.ROOT, "%.4f", x);
        int n = s.length();
        while (s.charAt(n - 1) == '0') n--;
        if (s.charAt(n - 1) == '.') n--;
        return s.substring(0, n);
    }
    static String xml(String s) {
        StringBuilder b = new StringBuilder();
        for (char c : s.toCharArray()) if (c == '&') b.append("&amp;"); else if (c == '<') b.append("&lt;"); else if (c == '>') b.append("&gt;"); else if (c >= ' ' && c < 0xFFFE) b.append(c);
        return b.toString();
    }
    private static String day(long t, TimeZone z) { return num5((t + z.getOffset(t)) / 86400000.0 + 25569); }
    private static String num5(double x) { return String.format(Locale.ROOT, "%.8f", x); }
    private static String text(String at, String s, int style) { return "<c r=\"" + at + "\" t=\"inlineStr\" s=\"" + style + "\"><is><t>" + xml(s) + "</t></is></c>"; }
    private static String cell(String at, String v, int style) { return "<c r=\"" + at + "\" s=\"" + style + "\"><v>" + v + "</v></c>"; }
    private static void file(ZipOutputStream z, String name, String s) throws IOException { z.putNextEntry(new ZipEntry(name)); z.write(s.getBytes(StandardCharsets.UTF_8)); z.closeEntry(); }

    static final String NS = "http://schemas.openxmlformats.org/", X = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n",
        MAIN = " xmlns=\"" + NS + "spreadsheetml/2006/main\"", REL = NS + "officeDocument/2006/relationships";

    /** the sheets with the readings, a sheet with the sums and a chart of the power */
    public void excel(OutputStream to, final TimeZone zone) throws IOException {
        flush();
        final Rec sum = open(file);
        final String readings = Lang.t("Покази", "Readings");
        int sheets = Math.max(1, (sum.count + SHEET - 1) / SHEET);
        final ZipOutputStream z = new ZipOutputStream(new BufferedOutputStream(to, 65536));
        StringBuilder types = new StringBuilder(X + "<Types xmlns=\"" + NS + "package/2006/content-types\"><Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/><Default Extension=\"xml\" ContentType=\"application/xml\"/>"
            + "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/><Override PartName=\"/xl/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml\"/>"
            + "<Override PartName=\"/xl/drawings/drawing1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.drawing+xml\"/><Override PartName=\"/xl/charts/chart1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.drawingml.chart+xml\"/>");
        StringBuilder book = new StringBuilder(X + "<workbook" + MAIN + " xmlns:r=\"" + REL + "\"><sheets>"), rels = new StringBuilder(X + "<Relationships xmlns=\"" + NS + "package/2006/relationships\">");
        for (int i = 1; i <= sheets + 1; i++) {
            types.append("<Override PartName=\"/xl/worksheets/sheet").append(i).append(".xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>");
            book.append("<sheet name=\"").append(i == 1 ? Lang.t("Підсумок", "Summary") : i == 2 ? readings : readings + " " + (i - 1)).append("\" sheetId=\"").append(i).append("\" r:id=\"rId").append(i).append("\"/>");
            rels.append("<Relationship Id=\"rId").append(i).append("\" Type=\"" + REL + "/worksheet\" Target=\"worksheets/sheet").append(i).append(".xml\"/>");
        }
        file(z, "[Content_Types].xml", types + "</Types>");
        file(z, "_rels/.rels", X + "<Relationships xmlns=\"" + NS + "package/2006/relationships\"><Relationship Id=\"rId1\" Type=\"" + REL + "/officeDocument\" Target=\"xl/workbook.xml\"/></Relationships>");
        file(z, "xl/workbook.xml", book + "</sheets></workbook>");
        file(z, "xl/_rels/workbook.xml.rels", rels + "<Relationship Id=\"rId" + (sheets + 2) + "\" Type=\"" + REL + "/styles\" Target=\"styles.xml\"/></Relationships>");
        // styles: 0 plain, 1 heading, 2 date and time, 3 0.00, 4 0.000, 5 whole, 6 bold, 7 [h]:mm:ss
        String[] xf = {"0\" fontId=\"0", "0\" fontId=\"1", "164\" fontId=\"0", "2\" fontId=\"0", "165\" fontId=\"0", "1\" fontId=\"0", "0\" fontId=\"2", "46\" fontId=\"0"};
        StringBuilder st = new StringBuilder(X + "<styleSheet" + MAIN + "><numFmts count=\"2\"><numFmt numFmtId=\"164\" formatCode=\"dd\\.mm\\.yyyy\\ hh:mm:ss\"/><numFmt numFmtId=\"165\" formatCode=\"0.000\"/></numFmts>"
            + "<fonts count=\"3\"><font><sz val=\"11\"/><name val=\"Calibri\"/></font><font><b/><sz val=\"11\"/><color rgb=\"FFFFFFFF\"/><name val=\"Calibri\"/></font><font><b/><sz val=\"14\"/><name val=\"Calibri\"/></font></fonts>"
            + "<fills count=\"3\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill><fill><patternFill patternType=\"solid\"><fgColor rgb=\"FF0E7C70\"/></patternFill></fill></fills>"
            + "<borders count=\"1\"><border/></borders><cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/></cellStyleXfs><cellXfs count=\"8\">");
        for (int i = 0; i < 8; i++) st.append("<xf numFmtId=\"").append(xf[i]).append("\" fillId=\"").append(i == 1 ? 2 : 0).append("\" borderId=\"0\" xfId=\"0\" applyNumberFormat=\"1\" applyFont=\"1\" applyFill=\"1\"/>");
        file(z, "xl/styles.xml", st + "</cellXfs><cellStyles count=\"1\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/></cellStyles></styleSheet>");
        String[] a = {Lang.t("Початок", "Start"), Lang.t("Кінець", "End"), Lang.t("Тривалість", "Duration"), Lang.t("Енергія, кВт·год", "Energy, kWh"), Lang.t("Середня потужність, Вт", "Average power, W"), Lang.t("Найбільша потужність, Вт", "Highest power, W"), Lang.t("Вартість за лічильником приладу", "Cost by the meter of the device"), Lang.t("Кількість показів", "Number of readings")};
        String[] v = {day(sum.start, zone), day(sum.end, zone), num5((sum.end - sum.start) / 86400000.0), String.format(Locale.ROOT, "%.6f", sum.wh / 1000), num(sum.average()), num(sum.max), num(sum.cost), "" + sum.count};
        int[] f = {2, 2, 7, 4, 3, 3, 3, 5};
        StringBuilder s = new StringBuilder(X + "<worksheet" + MAIN + " xmlns:r=\"" + REL + "\"><cols><col min=\"1\" max=\"1\" width=\"34\" customWidth=\"1\"/><col min=\"2\" max=\"2\" width=\"21\" customWidth=\"1\"/></cols><sheetData><row r=\"1\">" + text("A1", sum.name.isEmpty() ? Lang.t("Запис ATORCH S1BW", "ATORCH S1BW recording") : sum.name, 6) + "</row>");
        for (int i = 0; i < a.length; i++) s.append("<row r=\"").append(i + 3).append("\">").append(text("A" + (i + 3), a[i], 0)).append(cell("B" + (i + 3), v[i], f[i])).append("</row>");
        file(z, "xl/worksheets/sheet1.xml", s + "</sheetData><drawing r:id=\"rId1\"/></worksheet>");
        file(z, "xl/worksheets/_rels/sheet1.xml.rels", X + "<Relationships xmlns=\"" + NS + "package/2006/relationships\"><Relationship Id=\"rId1\" Type=\"" + REL + "/drawing\" Target=\"../drawings/drawing1.xml\"/></Relationships>");
        file(z, "xl/drawings/_rels/drawing1.xml.rels", X + "<Relationships xmlns=\"" + NS + "package/2006/relationships\"><Relationship Id=\"rId1\" Type=\"" + REL + "/chart\" Target=\"../charts/chart1.xml\"/></Relationships>");
        file(z, "xl/drawings/drawing1.xml", X + "<xdr:wsDr xmlns:xdr=\"" + NS + "drawingml/2006/spreadsheetDrawing\" xmlns:a=\"" + NS + "drawingml/2006/main\"><xdr:twoCellAnchor><xdr:from><xdr:col>2</xdr:col><xdr:colOff>200000</xdr:colOff><xdr:row>1</xdr:row><xdr:rowOff>0</xdr:rowOff></xdr:from><xdr:to><xdr:col>16</xdr:col><xdr:colOff>0</xdr:colOff><xdr:row>24</xdr:row><xdr:rowOff>0</xdr:rowOff></xdr:to>"
            + "<xdr:graphicFrame macro=\"\"><xdr:nvGraphicFramePr><xdr:cNvPr id=\"2\" name=\"Power\"/><xdr:cNvGraphicFramePr/></xdr:nvGraphicFramePr><xdr:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"0\" cy=\"0\"/></xdr:xfrm><a:graphic><a:graphicData uri=\"" + NS + "drawingml/2006/chart\"><c:chart xmlns:c=\"" + NS + "drawingml/2006/chart\" xmlns:r=\"" + REL + "\" r:id=\"rId1\"/></a:graphicData></a:graphic></xdr:graphicFrame><xdr:clientData/></xdr:twoCellAnchor></xdr:wsDr>");
        int last = Math.max(2, Math.min(sum.count, SHEET) + 1);
        String axis = "<c:scaling><c:orientation val=\"minMax\"/></c:scaling><c:delete val=\"0\"/>";
        file(z, "xl/charts/chart1.xml", X + "<c:chartSpace xmlns:c=\"" + NS + "drawingml/2006/chart\" xmlns:a=\"" + NS + "drawingml/2006/main\"><c:chart><c:title><c:tx><c:rich><a:bodyPr/><a:p><a:r><a:rPr lang=\"" + Lang.t("uk-UA", "en-US") + "\" sz=\"1200\"/><a:t>" + Lang.t("Потужність, Вт", "Power, W") + "</a:t></a:r></a:p></c:rich></c:tx><c:overlay val=\"0\"/></c:title><c:autoTitleDeleted val=\"0\"/><c:plotArea><c:layout/>"
            + "<c:scatterChart><c:scatterStyle val=\"lineMarker\"/><c:varyColors val=\"0\"/><c:ser><c:idx val=\"0\"/><c:order val=\"0\"/><c:spPr><a:ln w=\"15875\"><a:solidFill><a:srgbClr val=\"0E7C70\"/></a:solidFill></a:ln></c:spPr><c:marker><c:symbol val=\"none\"/></c:marker><c:xVal><c:numRef><c:f>'" + readings + "'!$A$2:$A$" + last + "</c:f></c:numRef></c:xVal><c:yVal><c:numRef><c:f>'" + readings + "'!$D$2:$D$" + last + "</c:f></c:numRef></c:yVal><c:smooth val=\"0\"/></c:ser><c:axId val=\"1\"/><c:axId val=\"2\"/></c:scatterChart>"
            + "<c:valAx><c:axId val=\"1\"/>" + axis + "<c:axPos val=\"b\"/><c:numFmt formatCode=\"hh:mm\" sourceLinked=\"0\"/><c:majorTickMark val=\"out\"/><c:minorTickMark val=\"none\"/><c:tickLblPos val=\"low\"/><c:crossAx val=\"2\"/><c:crosses val=\"autoZero\"/></c:valAx>"
            + "<c:valAx><c:axId val=\"2\"/>" + axis + "<c:axPos val=\"l\"/><c:majorGridlines><c:spPr><a:ln w=\"6350\"><a:solidFill><a:srgbClr val=\"D9D9D9\"/></a:solidFill></a:ln></c:spPr></c:majorGridlines><c:numFmt formatCode=\"General\" sourceLinked=\"0\"/><c:majorTickMark val=\"out\"/><c:minorTickMark val=\"none\"/><c:tickLblPos val=\"nextTo\"/><c:crossAx val=\"1\"/><c:crosses val=\"min\"/></c:valAx></c:plotArea><c:plotVisOnly val=\"1\"/><c:dispBlanksAs val=\"gap\"/></c:chart></c:chartSpace>");
        final String[] h = {Lang.t("Час", "Time"), Lang.t("Напруга, В", "Voltage, V"), Lang.t("Струм, А", "Current, A"), Lang.t("Потужність, Вт", "Power, W"), Lang.t("Частота, Гц", "Frequency, Hz"), Lang.t("Коеф. потужності", "Power factor"), Lang.t("Лічильник, кВт·год", "Meter, kWh"), Lang.t("Вартість за лічильником", "Cost by the meter"), Lang.t("Енергія запису, кВт·год", "Energy of the recording, kWh")};
        final int[] n = {0};
        final Rec run = new Rec(file);
        Row w = new Row() {
            final int[] style = {3, 4, 3, 3, 3, 4, 4};
            public void row(long t, double[] d) throws IOException {
                if (run.count > 0 && t <= run.end) return;
                if (n[0] % SHEET == 0) begin(n[0] / SHEET + 2);
                run.count(t, d);
                int r = n[0]++ % SHEET + 2;
                StringBuilder b = new StringBuilder("<row r=\"").append(r).append("\">").append(cell("A" + r, day(t, zone), 2));
                for (int i = 0; i < 7; i++) if (!Double.isNaN(d[i])) b.append(cell((char) ('B' + i) + "" + r, num(d[i]), style[i]));
                put(b.append(cell("I" + r, String.format(Locale.ROOT, "%.6f", run.wh / 1000), 4)).append("</row>").toString());
            }
            void begin(int i) throws IOException {
                if (i > 2) { put("</sheetData></worksheet>"); z.closeEntry(); }
                z.putNextEntry(new ZipEntry("xl/worksheets/sheet" + i + ".xml"));
                StringBuilder b = new StringBuilder(X + "<worksheet" + MAIN + "><sheetViews><sheetView workbookViewId=\"0\"><pane ySplit=\"1\" topLeftCell=\"A2\" activePane=\"bottomLeft\" state=\"frozen\"/></sheetView></sheetViews><cols><col min=\"1\" max=\"1\" width=\"20\" customWidth=\"1\"/><col min=\"2\" max=\"9\" width=\"17\" customWidth=\"1\"/></cols><sheetData><row r=\"1\">");
                for (int k = 0; k < h.length; k++) b.append(text((char) ('A' + k) + "1", h[k], 1));
                put(b + "</row>");
            }
            void put(String x) throws IOException { z.write(x.getBytes(StandardCharsets.UTF_8)); }
        };
        if (sum.count == 0) file(z, "xl/worksheets/sheet2.xml", X + "<worksheet" + MAIN + "><sheetData/></worksheet>");
        else { read(file, w); z.write("</sheetData></worksheet>".getBytes(StandardCharsets.UTF_8)); z.closeEntry(); }
        z.finish();
        z.flush();
    }

    /** for a check on a PC: file with the recording, xlsx, en for English */
    public static void main(String[] a) throws IOException {
        Lang.en = a.length > 2 && a[2].equals("en");
        try (OutputStream o = new FileOutputStream(a[1])) { open(new File(a[0])).excel(o, TimeZone.getTimeZone("Europe/Kyiv")); }
    }
}
