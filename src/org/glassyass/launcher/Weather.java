// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.Activity;
import android.content.*;
import android.graphics.*;
import android.graphics.drawable.*;
import android.net.Uri;
import android.os.*;
import android.text.*;
import android.view.*;
import android.view.inputmethod.*;
import android.widget.*;
import java.io.*;
import java.net.URL;
import java.lang.ref.WeakReference;
import java.util.*;
import java.util.concurrent.*;
import javax.net.ssl.HttpsURLConnection;
import org.json.*;
import static android.view.ViewGroup.LayoutParams.*;
import static android.graphics.Color.WHITE;

// Android handles TLS, JSON and local storage. One native plan drives the whole
// forecast, including its condition artwork, unit conversion and range geometry.
public final class Weather extends Activity {
    private static final String BASE="https://api.open-meteo.com/v1/forecast?";
    private static final String FIELDS="&current=temperature_2m,is_day,weather_code,apparent_temperature,"
        +"relative_humidity_2m,wind_speed_10m&hourly=temperature_2m,weather_code,is_day,precipitation_probability"
        +"&daily=weather_code,temperature_2m_max,temperature_2m_min&timezone=auto&forecast_days=10&forecast_hours=24";
    private static final String CITIES="https://geocoding-api.open-meteo.com/v1/search?count=10&name=";
    private static final int SOFT=0xcfeef5fe, BLUE=0xff70dcff;
    private final ExecutorService worker=Executors.newFixedThreadPool(2);
    private final Handler ui=new Handler(Looper.getMainLooper());
    private final Bitmap[] symbols=new Bitmap[10], skies=new Bitmap[10];
    private final ArrayList<JSONObject> saved=new ArrayList<>(Weather.CITIES_MAX);
    private SharedPreferences prefs;
    private FrameLayout root;
    private ImageView sky;
    private ScrollView forecastScroll;
    private HorizontalScrollView hourStrip;
    static native void motionFrame(float arrival,int scroll,int height,float[] out);
    private boolean selecting, fahrenheit;
    private int generation, background=-1;
    // Returning from Cities can reuse the last immutable sky without
    // pinning a 220 x 460 bitmap while that screen is hidden.
    private WeakReference<Bitmap> lastSky;
    private Future<?> pending;
    private Runnable delayed;
    private JSONObject place;
    private Forecast forecast;
    private LinearLayout results;
    private EditText input;
    private TextView update;
    private static final int HOURS=24, DAYS=10, STRIDE=5;
    private static final int INPUTS=6+5*HOURS+4*DAYS, TIMES=HOURS+DAYS;
    private static final int CONDITION=0, RANGE=2, DETAILS=3, TEMP=4+HOURS+DAYS,
        RAIN=TEMP+1+HOURS+2*DAYS;
    private static final int ICONS=(1+HOURS+DAYS)*STRIDE, SKY=ICONS+1, CARD=SKY+1, CONTROLS=CARD+1;
    // Density-dependent dimensions in weather_plan.h order.
    private static final int SYMBOL=0, HOUR_ICON_W=1, HOUR_ICON_H=2, SPACER=3, HOUR_W=4, HOUR_H=5,
        DAY_NAME_W=6, DAY_ICON_W=7, DAY_ICON_H=8, LOW_W=9, HIGH_W=10, DAY_H=11,
        BAND_H=12, STROKE=13, INSET=14, DIVIDER=15;
    // Whole dp through 124, then bindings for each row. Icons index the plan,
    // endpoints index Bands.bounds, and all other fields index forecast labels.
    private static final int PX=DIVIDER+1, HOUR_FIELDS=4, DAY_FIELDS=6,
        HOUR_ROWS=PX+125, DAY_ROWS=HOUR_ROWS+HOURS*HOUR_FIELDS;
    static final int LAYOUT_SIZE=DAY_ROWS+DAYS*DAY_FIELDS;
    // Per city count, the value and time offsets also give the total
    // storage for that many cities. The last slot reserves the sky mask.
    private static final int CITIES_MAX=8, CITY_FIELDS=3;
    private final int[] sizes=new int[LAYOUT_SIZE+(CITIES_MAX+1)*CITY_FIELDS];

    static native void rowSizes(float density,int[] sizes);
    static native String[] citySummaries(String[] times,double[] values,boolean unit,int[] skies);
    private static native void rangeBands(int[] plan,int width,int height,int inset,float[] bounds);

    private int dp(int n) { return sizes[PX+n]; }
    private TextView text(String s, int size, int color, boolean bold) {
        TextView v=Mini.text(this,s,size,color,bold);
        v.setShadowLayer(3,0,1,0x30000000);
        return v;
    }
    private LinearLayout row() {
        LinearLayout l=new LinearLayout(this);
        l.setGravity(Gravity.CENTER_VERTICAL);
        return l;
    }
    private static LinearLayout.LayoutParams weight() { return new LinearLayout.LayoutParams(0,-2,1); }
    private TextView button(String title, String label, Runnable task) {
        return Mini.button(this,title,label,task);
    }
    // Allocate only symbols needed by this screen. Paint all missing images in
    // one batch before binding the first view. Published images stay immutable.
    private void paint(Bitmap[] images,int mask,int width,int height,boolean sky) {
        int missing=0;
        for (int i=0;i<images.length;i++) {
            if ((mask&(1<<i))==0 || images[i]!=null) continue;
            images[i]=Bitmap.createBitmap(width,height,Bitmap.Config.ARGB_8888);
            missing|=1<<i;
        }
        if (missing!=0) Mini.paintWeatherBatch(images,missing,sky);
    }
    private void background(int kind) {
        if (kind<0) {
            sky.setImageDrawable(null);
            sky.setScaleX(1);
            sky.setScaleY(1);
            return;
        }
        Bitmap b=kind==background && lastSky!=null ? lastSky.get() : null;
        if (b==null) {
            b=Bitmap.createBitmap(220,460,Bitmap.Config.ARGB_8888);
            Mini.paintWeather(b,kind,true);
            lastSky=new WeakReference<>(b);
            background=kind;
        } else if (sky.getDrawable()!=null) return;
        sky.setImageBitmap(b);
    }
    private ImageView icon(int symbol) {
        ImageView v=new ImageView(this);
        v.setImageBitmap(symbols[symbol]);
        return v;
    }

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        MiniTask.begin(this);
        Mini.handleBack(this);
        rowSizes(getResources().getDisplayMetrics().density,sizes);
        prefs=getPreferences(MODE_PRIVATE);
        fahrenheit=prefs.getBoolean("fahrenheit",false);
        try {
            JSONArray list=new JSONArray(prefs.getString("cities","[]"));
            for (int i=0;i<list.length() && saved.size()<CITIES_MAX;i++) saved.add(list.getJSONObject(i));
        } catch (JSONException ignored) {}
        FrameLayout canvas=new FrameLayout(this);
        canvas.setBackgroundColor(Color.BLACK);
        sky=new ImageView(this);
        sky.setScaleType(ImageView.ScaleType.FIT_XY);
        canvas.addView(sky,-1,-1);
        root=new FrameLayout(this);
        canvas.addView(root,-1,-1);
        Mini.insets(getWindow(),root,false);
        setContentView(canvas);
        if (saved.isEmpty() || (state!=null && state.getBoolean("cities"))) cities();
        else select(saved.get(0));
    }
    @Override protected void onSaveInstanceState(Bundle b) {
        b.putBoolean("cities",selecting);
        super.onSaveInstanceState(b);
    }
    private void cancel() {
        ++generation;
        if (delayed!=null) ui.removeCallbacks(delayed);
        if (pending!=null) pending.cancel(true);
        pending=null;
        delayed=null;
    }
    @Override protected void onDestroy() {
        cancel();
        worker.shutdownNow();
        super.onDestroy();
    }
    @Override public void onBackPressed() {
        if (selecting && !saved.isEmpty()) select(saved.get(0));
        else finish();
    }
    private static JSONObject get(String address) throws IOException,JSONException {
        HttpsURLConnection c=(HttpsURLConnection)new URL(address).openConnection();
        c.setConnectTimeout(8000);
        c.setReadTimeout(9000);
        c.setInstanceFollowRedirects(false);
        c.setRequestProperty("User-Agent","GlassyAss-Weather/1 Android");
        try {
            if (c.getResponseCode()!=200) throw new IOException();
            ByteArrayOutputStream out=new ByteArrayOutputStream();
            try (InputStream in=c.getInputStream()) { UpdateFeed.copy(in,out,128*1024); }
            return new JSONObject(out.toString("UTF-8"));
        } finally { c.disconnect(); }
    }

    private String key(JSONObject city) { return "city-"+city.optLong("id"); }
    private String region(JSONObject city) {
        String area=city.optString("admin1"),country=city.optString("country");
        return area.isEmpty() || area.equals(city.optString("name")) ? country : area+", "+country;
    }
    private void cities() {
        cancel();
        boolean entering=!selecting;
        selecting=true;
        forecastScroll=null;
        hourStrip=null;
        update=null;
        forecast=null;
        place=null;
        root.removeAllViews();
        background(-1);
        LinearLayout page=Mini.column(this);
        page.setPadding(dp(16),dp(12),dp(16),0);
        root.addView(page,-1,-1);
        if (entering) SpringMotion.sheet(page);
        LinearLayout bar=row();
        TextView title=text("Weather",34,WHITE,true);
        title.setMaxLines(1);
        title.setAutoSizeTextTypeUniformWithConfiguration(12,34,1,android.util.TypedValue.COMPLEX_UNIT_SP);
        title.setGravity(Gravity.START);
        bar.addView(title,weight());
        bar.addView(button(fahrenheit?"°F":"°C","Change temperature unit",() -> {
            toggleUnit(); cities();
        }));
        bar.addView(new Space(this),dp(8),1);
        bar.addView(button("×","Close",this::onBackPressed));
        page.addView(bar);
        input=new EditText(this);
        input.setTextSize(17);
        input.setTextColor(WHITE);
        input.setHint("Search for a city or postcode");
        input.setHintTextColor(0xffacacb2);
        input.setSingleLine();
        input.setImeOptions(EditorInfo.IME_ACTION_SEARCH);
        input.setPadding(dp(16),0,dp(16),0);
        input.setBackground(Mini.glass(this,0xff1c1c1e,24));
        LinearLayout.LayoutParams searchBox=new LinearLayout.LayoutParams(-1,dp(48));
        searchBox.setMargins(0,dp(14),0,dp(12));
        // With a landscape keyboard the search box alone can fill the
        // remaining height. Let it scroll with the results.
        ScrollView scroll=new SpringScroll(this);
        LinearLayout search=Mini.column(this);
        search.addView(input,searchBox);
        results=Mini.column(this);
        search.addView(results);
        scroll.addView(search);
        page.addView(scroll);
        input.addTextChangedListener(new TextWatcher() {
            public void beforeTextChanged(CharSequence t,int s,int c,int a) {}
            public void onTextChanged(CharSequence t,int s,int b,int n) {}
            public void afterTextChanged(Editable text) { lookup(text.toString().trim(),420); }
        });
        input.setOnEditorActionListener((v,act,event) -> {
            lookup(v.getText().toString().trim(),0);
            return true;
        });
        listCities();
    }
    private void notice(String message) {
        TextView t=text(message,16,0xffc3c3cb,false);
        t.setPadding(dp(12),dp(20),dp(12),dp(14));
        t.setLineSpacing(dp(3),1);
        results.addView(t);
    }
    private void listCities() {
        results.removeAllViews();
        if (saved.isEmpty()) notice("Choose a city to see its forecast. Searches and the selected city’s coordinates go to Open-Meteo. Your GPS location stays private.");
        else {
            int n=saved.size();
            int end=LAYOUT_SIZE+n*CITY_FIELDS;
            double[] values=new double[sizes[end]];
            String[] times=new String[sizes[end+1]], local=new String[n];
            int[] kinds=new int[sizes[end+2]];
            for (int i=0,at=LAYOUT_SIZE;at<end;i++,at+=CITY_FIELDS) {
                int offset=sizes[at+1];
                try {
                    JSONObject json=new JSONObject(prefs.getString(key(saved.get(i)),""));
                    json.getLong("fetched"); // Same cache validity requirement as a full forecast.
                    local[i]=unpack(json,values,times,sizes[at],offset);
                } catch (JSONException ignored) { times[offset]=null; }
            }
            String[] cards=citySummaries(times,values,fahrenheit,kinds);
            paint(skies,kinds[n],360,125,true);
            for (int i=0,at=0;i<n;i++,at+=3)
                cityRow(saved.get(i),cards,at,local[i],kinds[i]<0?null:skies[kinds[i]]);
        }
        credit(results);
    }
    private void cityRow(JSONObject city,String[] cards,int at,String time,Bitmap backdrop) {
        boolean recent=cards!=null;
        LinearLayout line=row(), names=Mini.column(this);
        line.setPadding(dp(16),dp(14),dp(10),dp(14));
        if (backdrop==null) line.setBackground(Mini.glass(this,0xff1c1c1e,22));
        else {
            line.setBackground(new BitmapDrawable(getResources(),backdrop));
            line.setOutlineProvider(new ViewOutlineProvider() {
                @Override public void getOutline(View v, Outline o) {
                    o.setRoundRect(0,0,v.getWidth(),v.getHeight(),dp(22));
                }
            });
            line.setClipToOutline(true);
            line.setMinimumHeight(dp(124));
        }
        TextView name=text(city.optString("name"),recent?24:19,WHITE,true);
        name.setGravity(Gravity.START);
        name.setMaxLines(2);
        names.addView(name);
        TextView area=text(backdrop==null?region(city):time.substring(time.indexOf(' ')+1),15,WHITE,false);
        area.setGravity(Gravity.START);
        names.addView(area);
        if (backdrop!=null) {
            TextView condition=text(cards[at++],15,WHITE,true);
            condition.setPadding(0,dp(14),0,0);
            condition.setGravity(Gravity.START);
            names.addView(condition);
        }
        line.addView(names,weight());
        line.setOnClickListener(v -> select(city));
        SpringMotion.press(line,.035f);
        if (recent) {
            if (backdrop!=null) {
                LinearLayout readings=Mini.column(this);
                TextView temp=text(cards[at++],42,WHITE,false);
                temp.setTypeface(Typeface.create("sans-serif-light",Typeface.NORMAL));
                readings.addView(temp);
                readings.addView(text(cards[at],14,WHITE,true));
                line.addView(readings,dp(98),-2);
            }
            line.addView(button("−","Remove "+city.optString("name"),() -> {
                saveCities(city,true);
                listCities();
            }));
        } else line.addView(text("＋",24,WHITE,false),dp(42),-2);
        LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(-1,-2);
        lp.bottomMargin=dp(10);
        results.addView(line,lp);
    }
    private void lookup(String query, int delay) {
        cancel();
        if (query.length()<2) { listCities(); return; }
        int id=generation;
        results.removeAllViews();
        notice("Searching…");
        delayed=() -> pending=worker.submit(() -> {
            try {
                JSONArray list=get(CITIES+Uri.encode(query)).optJSONArray("results");
                ui.post(() -> {
                    if (generation!=id) return;
                    results.removeAllViews();
                    if (list==null || list.length()==0) notice("No cities found. Try another spelling.");
                    else for (int i=0;i<list.length();i++) {
                        JSONObject city=list.optJSONObject(i);
                        if (city!=null && city.has("id") && city.has("latitude") && city.has("longitude"))
                            cityRow(city,null,0,null,null);
                    }
                    credit(results);
                    if (Mini.motion(this)) {
                        results.animate().cancel();
                        results.setTranslationY(dp(14));
                        results.animate().translationY(0).setDuration(235)
                            .setInterpolator(SpringMotion.TIMING).start();
                    }
                });
            } catch (IOException | JSONException e) {
                ui.post(() -> {
                    if (generation!=id) return;
                    results.removeAllViews(); notice("Couldn’t reach city search. Check your connection.");
                    results.addView(button("Try Again","Retry search",() -> lookup(query,0)));
                });
            }
        });
        ui.postDelayed(delayed,delay);
    }
    // Retained entries keep their order. Remove by descending index, then prepend.
    private static native int cityEdits(long[] ids,long selected,int removeAt);
    private void saveCities(JSONObject city,boolean remove) {
        int at=remove?saved.indexOf(city):-1;
        if (remove && at<0) return;
        long[] ids=new long[saved.size()];
        for (int i=0;i<ids.length;i++) ids[i]=saved.get(i).optLong("id");
        int evict=cityEdits(ids,city.optLong("id"),at);
        SharedPreferences.Editor edit=prefs.edit();
        if (evict>=0) edit.remove(key(saved.get(evict)));
        for (int i=ids.length-1;i>=0;i--) if (ids[i]!=0) saved.remove(i);
        if (!remove) saved.add(0,city);
        edit.putString("cities",new JSONArray(saved).toString()).apply();
    }
    private void select(JSONObject city) {
        cancel();
        if (input!=null) getSystemService(InputMethodManager.class).hideSoftInputFromWindow(input.getWindowToken(),0);
        input=null;
        results=null;
        selecting=false;
        place=city;
        saveCities(city,false);
        forecast=cached(city);
        if (forecast!=null) render();
        if (forecast==null || !forecast.fresh()) refresh();
    }
    private void toggleUnit() {
        fahrenheit=!fahrenheit;
        prefs.edit().putBoolean("fahrenheit",fahrenheit).apply();
    }
    private Forecast cached(JSONObject city) {
        try {
            Forecast target=new Forecast();
            target.read(new JSONObject(prefs.getString(key(city),"")),fahrenheit);
            return target;
        } catch (JSONException ignored) { return null; }
    }
    private void refresh() {
        cancel();
        if (forecast==null) loading(false);
        else if (update!=null) { update.setEnabled(false); update.setText("Updating…"); }
        int id=generation;
        boolean unit=fahrenheit;
        String address=BASE+"latitude="+place.optDouble("latitude")+"&longitude="+place.optDouble("longitude")+FIELDS;
        pending=worker.submit(() -> {
            try {
                JSONObject data=get(address).put("fetched",System.currentTimeMillis());
                Forecast fresh=new Forecast();
                fresh.read(data,unit);
                ui.post(() -> {
                    if (generation!=id) return;
                    prefs.edit().putString(key(place),data.toString()).apply();
                    forecast=fresh;
                    render();
                });
            } catch (IOException | JSONException e) {
                ui.post(() -> {
                    if (generation!=id) return;
                    if (forecast==null) loading(true);
                    else {
                        update.setEnabled(true);
                        update.setText("Refresh");
                        Toast.makeText(this,"Couldn’t refresh. Showing saved forecast.",Toast.LENGTH_LONG).show();
                    }
                });
            }
        });
    }
    private static String unpack(JSONObject json,double[] values,String[] local,int k,int offset) throws JSONException {
        JSONObject current=json.getJSONObject("current"), hour=json.getJSONObject("hourly"),
            daily=json.getJSONObject("daily");
        String time=current.getString("time").replace('T',' ');
        values[k++]=current.getDouble("temperature_2m");
        values[k++]=current.getDouble("apparent_temperature");
        values[k++]=current.getInt("weather_code");
        values[k++]=current.getInt("is_day");
        values[k++]=current.getInt("relative_humidity_2m");
        values[k++]=current.getDouble("wind_speed_10m");
        JSONArray temperatures=hour.getJSONArray("temperature_2m"), codes=hour.getJSONArray("weather_code"),
            daylight=hour.getJSONArray("is_day"), rain=hour.getJSONArray("precipitation_probability"),
            times=hour.getJSONArray("time");
        for (int i=0;i<HOURS;i++) {
            values[k++]=temperatures.getDouble(i);
            values[k++]=codes.getInt(i);
            values[k++]=daylight.getInt(i);
            values[k++]=rain.optInt(i,0);
            local[offset++]=times.getString(i);
            k++; // Hour filled by localTimes.
        }
        JSONArray low=daily.getJSONArray("temperature_2m_min"), high=daily.getJSONArray("temperature_2m_max");
        codes=daily.getJSONArray("weather_code");
        times=daily.getJSONArray("time");
        for (int i=0;i<DAYS;i++) {
            values[k++]=low.getDouble(i);
            values[k++]=high.getDouble(i);
            values[k++]=codes.getInt(i);
            local[offset++]=times.getString(i);
            k++; // ISO weekday.
        }
        return time;
    }

    private final class Forecast {
        final double[] values=new double[INPUTS];
        final int[] plan=new int[CONTROLS+1];
        long fetched;
        String time;
        String[] labels;
        boolean unit;

        void read(JSONObject json,boolean fahrenheit) throws JSONException {
            fetched=json.getLong("fetched");
            String[] local=new String[TIMES];
            time=unpack(json,values,local,0,0);
            unit=fahrenheit;
            labels=Mini.readForecast(values,unit,fetched,System.currentTimeMillis(),plan,local);
            if (labels==null) throw new JSONException("Missing temperatures");
        }
        TextView units;
        final TextView[] readings=new TextView[RAIN];
        TextView reading(int at,int size,int color,boolean bold) {
            return readings[at]=text(labels[at],size,color,bold);
        }
        void updateUnit() {
            if (unit==fahrenheit) return;
            unit=fahrenheit;
            labels=Mini.weatherReport(values,unit,fetched,System.currentTimeMillis(),plan);
        }
        boolean fresh() { return plan[3]!=0; }
    }
    private void loading(boolean error) {
        root.removeAllViews();
        background(1);
        LinearLayout center=Mini.column(this);
        center.setGravity(Gravity.CENTER);
        center.addView(text(place.optString("name"),32,WHITE,true));
        TextView msg=text(error?"Forecast unavailable":"Loading forecast…",19,SOFT,false);
        msg.setPadding(0,dp(16),0,dp(24)); center.addView(msg);
        if (error) center.addView(button("Try Again","Retry forecast",this::refresh));
        center.addView(button("Cities","Choose city",this::cities));
        ScrollView scroll=new SpringScroll(this);
        scroll.setFillViewport(true);
        scroll.addView(center);
        root.addView(scroll,-1,-1);
        SpringMotion.enter(scroll,0,dp(15),.98f,SpringMotion.CRISP);
    }
    private void divider(LinearLayout card) {
        View line=new View(this); line.setBackgroundColor(0x30ffffff);
        card.addView(line,-1,sizes[DIVIDER]);
    }
    private LinearLayout card(LinearLayout page,String label) {
        LinearLayout card=Mini.column(this);
        card.setBackground(Mini.glass(this,forecast.plan[CARD],19));
        card.setPadding(dp(14),dp(12),dp(14),dp(6));
        LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(-1,-2);
        lp.bottomMargin=dp(12);
        page.addView(card,lp);
        TextView title=text(label,13,SOFT,true);
        title.setGravity(Gravity.START);
        title.setPadding(0,0,0,dp(10));
        card.addView(title);
        return card;
    }
    private void credit(LinearLayout page) {
        TextView v=text("Weather by Open-Meteo  ·  Locations by GeoNames",13,SOFT,false);
        v.setMinHeight(dp(48)); v.setOnClickListener(b -> {
            try { startActivity(new Intent(Intent.ACTION_VIEW,Uri.parse("https://open-meteo.com/"))); }
            catch (ActivityNotFoundException ignored) {}
        });
        page.addView(v);
    }
    private void render() {
        // A background refresh must not replay the entrance or lose the
        // user's place in either the daily list or the hourly strip.
        boolean replacing=forecastScroll!=null;
        int y=replacing ? forecastScroll.getScrollY() : 0;
        int x=replacing ? hourStrip.getScrollX() : 0;
        root.removeAllViews();
        Forecast f=forecast;
        int[] p=f.plan;
        f.updateUnit();
        background(p[SKY]);
        paint(symbols,p[ICONS],sizes[SYMBOL],sizes[SYMBOL],false);
        ScrollView scroll=new SpringScroll(this);
        forecastScroll=scroll;
        scroll.setId(android.R.id.list);
        scroll.setVerticalScrollBarEnabled(false);
        LinearLayout page=Mini.column(this);
        scroll.setPadding(0,dp(48),0,dp(70));
        scroll.setVerticalFadingEdgeEnabled(true);
        scroll.setFadingEdgeLength(dp(18));
        page.setPadding(dp(16),0,dp(16),dp(12));
        scroll.addView(page);
        root.addView(scroll);
        LinearLayout hero=Mini.column(this);
        page.addView(hero);
        TextView name=text(place.optString("name"),34,WHITE,false);
        name.setMaxLines(2); name.setEllipsize(TextUtils.TruncateAt.END);
        hero.addView(name);
        TextView degrees=f.reading(TEMP,94,WHITE,false);
        degrees.setTypeface(Typeface.create("sans-serif-thin",Typeface.NORMAL));
        degrees.setPadding(dp(20),0,0,0);
        hero.addView(degrees);
        hero.addView(text(f.labels[CONDITION],21,WHITE,true));
        TextView range=f.reading(RANGE,18,WHITE,true);
        range.setPadding(0,dp(3),0,dp(22)); hero.addView(range);
        if (!f.fresh()) {
            TextView stale=text("Saved forecast · "+f.time,15,WHITE,true);
            stale.setPadding(0,0,0,dp(15)); page.addView(stale);
        }
        LinearLayout hour=card(page,"HOURLY FORECAST");
        divider(hour);
        HorizontalScrollView strip=new SpringScroll.Row(this);
        hourStrip=strip;
        strip.setHorizontalScrollBarEnabled(false);
        LinearLayout cells=row();
        int at=HOUR_ROWS;
        while (at<DAY_ROWS) {
            LinearLayout cell=Mini.column(this);
            cell.setGravity(Gravity.CENTER);
            cell.addView(text(f.labels[sizes[at++]],14,WHITE,true));
            cell.addView(icon(p[sizes[at++]]),sizes[HOUR_ICON_W],sizes[HOUR_ICON_H]);
            String rain=f.labels[sizes[at++]];
            if (rain!=null) cell.addView(text(rain,12,BLUE,true));
            else cell.addView(new Space(this),1,sizes[SPACER]);
            cell.addView(f.reading(sizes[at++],19,WHITE,true));
            cells.addView(cell,sizes[HOUR_W],sizes[HOUR_H]);
        }
        strip.addView(cells);
        hour.addView(strip);
        LinearLayout daily=card(page,"10-DAY FORECAST");
        Bands bands=new Bands(p);
        while (at<LAYOUT_SIZE) {
            divider(daily);
            LinearLayout line=row();
            TextView dow=text(f.labels[sizes[at++]],18,WHITE,true);
            dow.setGravity(Gravity.START);
            line.addView(dow,sizes[DAY_NAME_W],-2);
            line.addView(icon(p[sizes[at++]]),sizes[DAY_ICON_W],sizes[DAY_ICON_H]);
            line.addView(f.reading(sizes[at++],18,SOFT,false),sizes[LOW_W],-2);
            int high=sizes[at++];
            line.addView(new Range(bands,sizes[at++],sizes[at++]),weight());
            line.addView(f.reading(high,18,WHITE,true),sizes[HIGH_W],-2);
            daily.addView(line,-1,sizes[DAY_H]);
        }
        LinearLayout info=card(page,"CURRENT CONDITIONS");
        divider(info);
        TextView details=f.reading(DETAILS,16,WHITE,false);
        details.setPadding(0,dp(10),0,dp(10));
        info.addView(details);
        page.addView(text("Local time of forecast · "+f.time,14,SOFT,false));
        credit(page);
        TextView compact=text(summary(f),16,WHITE,true);
        compact.setSingleLine();
        compact.setEllipsize(TextUtils.TruncateAt.END);
        compact.setPadding(dp(16),dp(9),dp(16),dp(9));
        compact.setBackground(Mini.glass(this,p[CONTROLS],22));
        compact.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);
        FrameLayout.LayoutParams pin=new FrameLayout.LayoutParams(-2,-2,Gravity.TOP|Gravity.CENTER_HORIZONTAL);
        pin.setMargins(dp(12),dp(6),dp(12),0);
        root.addView(compact,pin);
        LinearLayout controls=row();
        controls.setBackground(Mini.glass(this,p[CONTROLS],35));
        controls.setPadding(dp(5),dp(5),dp(5),dp(5));
        SpringMotion pulse=new SpringMotion(degrees,SpringMotion.BOUNCY,amount -> {
            float scale=1-amount;
            degrees.setScaleX(scale);
            degrees.setScaleY(scale);
            compact.setScaleX(scale);
            compact.setScaleY(scale);
        });
        controls.addView(f.units=button(fahrenheit?"°F":"°C","Change temperature unit",() -> {
            toggleUnit();
            if (!update.isEnabled() || !Mini.weatherUnits(f.values,fahrenheit,f.fetched,
                    System.currentTimeMillis(),p,f.labels)) { render(); return; }
            f.unit=fahrenheit;
            for (int i=0;i<f.readings.length;i++)
                if (f.readings[i]!=null) f.readings[i].setText(f.labels[i]);
            f.units.setText(fahrenheit?"°F":"°C");
            compact.setText(summary(f));
            pulse.pulse();
        }));
        update=button("Refresh","Refresh forecast",this::refresh);
        update.setMaxLines(1);
        update.setAutoSizeTextTypeUniformWithConfiguration(10,17,1,android.util.TypedValue.COMPLEX_UNIT_SP);
        controls.addView(update,new LinearLayout.LayoutParams(-2,-2,1));
        controls.addView(button("Cities","Manage cities",this::cities));
        FrameLayout.LayoutParams lp=new FrameLayout.LayoutParams(-2,-2,Gravity.BOTTOM|Gravity.CENTER_HORIZONTAL);
        lp.bottomMargin=dp(8);
        root.addView(controls,lp);
        if (replacing) {
            scroll.post(() -> {
                if (scroll==forecastScroll) {
                    scroll.scrollTo(0,y);
                    strip.scrollTo(x,0);
                }
            });
        } else SpringMotion.sheet(controls);

        // Only the hero and sky change while scrolling. No frame callbacks
        // are kept alive for an idle forecast.
        boolean motion=Mini.motion(this);
        class Presentation implements SpringMotion.Frame {
            final float[] frame=new float[8]; // WM_* order in weather_plan.h
            // Reserve space once per layout, even with enlarged system text.
            void fit() {
                int bottom=controls.getHeight()+dp(14);
                int top=compact.getHeight()+dp(12);
                if (top*3>scroll.getHeight()-bottom) top=0;
                scroll.setPadding(0,top,0,bottom);
                collapse(scroll.getScrollY());
            }
            float progress=1;
            void section(View card,float visible,int lift) {
                card.setAlpha(visible);
                card.setTranslationY(dp(lift)*(1-visible));
            }
            void pin(float amount) {
                if (scroll.getPaddingTop()==0) amount=0;
                compact.setAlpha(amount);
                if (motion) compact.setTranslationY(-dp(9)*(1-amount));
            }
            void collapse(int offset) {
                if (!motion) {
                    pin(offset>=hero.getBottom() ? 1 : 0);
                    return;
                }
                motionFrame(progress,offset,hero.getBottom(),frame);
                hero.setAlpha(frame[0]);
                hero.setScaleX(frame[1]);
                hero.setScaleY(frame[1]);
                pin(frame[2]);
                sky.setScaleX(frame[3]);
                sky.setScaleY(frame[3]);
            }
            public void draw(float value) {
                progress=value;
                collapse(scroll.getScrollY());
                if (!motion) return;
                hero.setTranslationY(dp(18)*(1-value));
                section(hour,frame[4],28);
                section(daily,frame[5],40);
                section(info,frame[6],52);
                if (bands.reveal!=frame[7]) {
                    bands.reveal=frame[7];
                    for (Range bar:bands.ranges) if (bar!=null) bar.invalidate();
                }
            }
        }
        Presentation presentation=new Presentation();
        scroll.setOnScrollChangeListener((v,sx,sy,ox,oy) -> presentation.collapse(sy));
        View.OnLayoutChangeListener size=(v,l,t,r,b,ol,ot,or,ob) -> presentation.fit();
        compact.addOnLayoutChangeListener(size);
        controls.addOnLayoutChangeListener(size);
        scroll.addOnLayoutChangeListener(size);
        if (!replacing && motion) {
            presentation.draw(0);
            new SpringMotion(page,SpringMotion.SHEET,presentation).to(1);
        } else presentation.draw(1);
    }

    private String summary(Forecast f) {
        return place.optString("name")+"  "+f.labels[TEMP]+"  ·  "+f.labels[CONDITION];
    }
    // Snapshot the native endpoints and the matching gradient on size changes.
    // Rows share immutable paints, including during a partial relayout.
    private final class Bands {
        final int[] plan;
        final float[] bounds=new float[4+2*DAYS];
        final Range[] ranges=new Range[DAYS];
        int count;
        float reveal=1;
        final Paint track=new Paint(Paint.ANTI_ALIAS_FLAG);
        Paint segment;
        int width=-1, height=-1;
        Bands(int[] plan) {
            this.plan=plan;
            track.setStrokeWidth(sizes[STROKE]);
            track.setStrokeCap(Paint.Cap.ROUND);
            track.setColor(0x36041c38);
        }
        void layout(int w,int h) {
            if (w==width && h==height) return;
            rangeBands(plan,w,h,sizes[INSET],bounds);
            if (w!=width) {
                segment=new Paint(track);
                segment.setColor(WHITE);
                segment.setShader(new LinearGradient(0,0,bounds[3],0,
                    new int[]{0xff63d4f3,0xff8fe197,0xffffd655,0xffff9e27},null,Shader.TileMode.CLAMP));
            }
            width=w;
            height=h;
        }
    }
    private final class Range extends View {
        final Bands bands;
        final int lowIndex,highIndex;
        float start,end,y,left,right;
        Paint segment;
        Range(Bands bands,int lowIndex,int highIndex) {
            super(Weather.this);
            this.bands=bands;
            bands.ranges[bands.count++]=this;
            this.lowIndex=lowIndex;
            this.highIndex=highIndex;
            setMinimumHeight(sizes[BAND_H]);
        }
        @Override protected void onSizeChanged(int width,int height,int oldW,int oldH) {
            bands.layout(width,height);
            segment=bands.segment;
            float[] bounds=bands.bounds;
            start=bounds[0]; end=bounds[1]; y=bounds[2];
            left=bounds[lowIndex]; right=bounds[highIndex];
        }
        @Override protected void onDraw(Canvas c) {
            c.drawLine(start,y,end,y,bands.track);
            if (bands.reveal>0) c.drawLine(left,y,left+(right-left)*bands.reveal,y,segment);
        }
    }
}
