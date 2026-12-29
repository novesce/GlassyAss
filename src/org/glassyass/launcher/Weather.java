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

// Android handles TLS, JSON and local storage. One native plan drives the whole
// forecast, including its condition artwork, unit conversion and range geometry.
public final class Weather extends LauncherActivity {
    private static final String BASE="https://api.open-meteo.com/v1/forecast?";
    private static final String FIELDS="&current=temperature_2m,is_day,weather_code,apparent_temperature,"
        +"relative_humidity_2m,wind_speed_10m&hourly=temperature_2m,weather_code,is_day,precipitation_probability"
        +"&daily=weather_code,temperature_2m_max,temperature_2m_min&timezone=auto&forecast_days=10&forecast_hours=24";
    private static final String CITIES="https://geocoding-api.open-meteo.com/v1/search?count=10&name=";
    // Weather presentation in native/weather_plan.c. Role indices point
    // directly into the display record. No JNI per label or day.
    private static final int TITLE=0, NOTICE=1, LOADING=9, STATUS=10,
        CREDIT=12, CHANCE=17, PIN=21, INPUT=22;
    private final ExecutorService worker=Executors.newFixedThreadPool(2);
    private final Handler ui=new Handler(Looper.getMainLooper());
    private final Bitmap[] symbols=new Bitmap[10], skies=new Bitmap[10];
    private final ArrayList<JSONObject> saved=new ArrayList<>(Weather.CITIES_MAX);
    private SharedPreferences prefs;
    private FrameLayout root;
    private ImageView sky;
    private ScrollView forecastScroll;
    private HorizontalScrollView hourStrip;
    static native void motionFrame(float arrival,int scroll,int height,float density,boolean pin,float[] out);
    static native String[] currentTile(String city,float temperature,int code,boolean day,
                                      boolean unit,long fetched,long now);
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
    private static final int CONDITION=0, TEMP=4+HOURS+DAYS, RAIN=TEMP+1+HOURS+2*DAYS;
    private static final int ICONS=(1+HOURS+DAYS)*STRIDE, SKY=ICONS+1, CARD=SKY+1, CONTROLS=CARD+1;
    private static final int SYMBOL=0, BAND_H=12, STROKE=13, INSET=14, PX=16;
    static final int LAYOUT_SIZE=PX+125+HOURS*4+DAYS*6;
    // Per city count, the value and time offsets also give the total
    // storage for that many cities. The last slot reserves the sky mask.
    private static final int CITIES_MAX=8, CITY_FIELDS=3;
    static final int TYPE=LAYOUT_SIZE+(CITIES_MAX+1)*CITY_FIELDS, PAINT=TYPE+2*(INPUT+1),
        SCREEN=PAINT+11;
    private static final int FORECAST=SCREEN, RESULT_ROW=SCREEN+1, SAVED_ROW=SCREEN+2, SKY_ROW=SCREEN+3;
    private static final int COLUMN=-1, CENTER=-2, LINE=-3, SCROLL=-4, CARD_GROUP=-5, DIVIDER=-6,
        ICON=-7, RANGE=-8, DEFAULT=-3;
    private int[] sizes;
    static native int[] viewPlan(float density);

    static native void rowSizes(float density,int[] sizes);
    static native String[] citySummaries(String[] times,double[] values,boolean unit,int[] skies);
    private static native void rangeBands(int[] plan,int width,int height,int inset,float[] bounds);

    private int dp(int n) { return sizes[PX+n]; }
    private TextView text(String s, int role) {
        int at=TYPE+2*role, style=sizes[at];
        TextView v=Mini.text(this,s,style&255,sizes[at+1],(style&256)!=0);
        v.setShadowLayer(3,0,1,sizes[PAINT]);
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

    private final int fonts = LauncherFonts.generation();
    @Override protected void onRestart() {
        super.onRestart();
        if (fonts!=LauncherFonts.generation()) recreate();
    }
    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        MiniTask.begin(this);
        Mini.handleBack(this);
        sizes=viewPlan(getResources().getDisplayMetrics().density);
        prefs=getPreferences(MODE_PRIVATE);
        fahrenheit=prefs.getBoolean("fahrenheit",false);
        try {
            JSONArray list=new JSONArray(prefs.getString("cities","[]"));
            for (int i=0;i<list.length() && saved.size()<CITIES_MAX;i++) saved.add(list.getJSONObject(i));
        } catch (JSONException ignored) {}
        FrameLayout canvas=new FrameLayout(this);
        canvas.setBackgroundColor(sizes[PAINT+10]);
        sky=new ImageView(this);
        sky.setScaleType(ImageView.ScaleType.FIT_XY);
        canvas.addView(sky,-1,-1);
        root=new FrameLayout(this);
        canvas.addView(root,-1,-1);
        Mini.insets(getWindow(),root,false);
        setContentView(canvas);
        if (saved.isEmpty() || (state!=null && state.getBoolean("cities"))) cities();
        else select(saved.get(0),state==null);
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

    private static String key(JSONObject city) { return "city-"+city.optLong("id"); }
    private String region(JSONObject city) {
        String area=city.optString("admin1"),country=city.optString("country");
        return area.isEmpty() || area.equals(city.optString("name")) ? country : area+", "+country;
    }
    // weather_symbol in native/mini.h
    private static final int NIGHT_SKY = 1, PARTLY_NIGHT = 3;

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
        // Use the same native evening sky as the forecast while choosing a
        // first city. No GPS request, synthetic temperature or running animation.
        background(saved.isEmpty() ? NIGHT_SKY : -1);
        LinearLayout page=Mini.column(this);
        page.setPadding(dp(16),dp(12),dp(16),0);
        root.addView(page,-1,-1);
        if (entering) SpringMotion.sheet(page);
        LinearLayout bar=row();
        TextView title=text("Weather",TITLE);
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
        input.setTypeface(LauncherFonts.face(this,false));
        input.setTextSize(sizes[TYPE+2*INPUT]);
        input.setTextColor(sizes[TYPE+2*INPUT+1]);
        input.setHint("Search for a city or postcode");
        input.setHintTextColor(sizes[PAINT+1]);
        input.setSingleLine();
        input.setImeOptions(EditorInfo.IME_ACTION_SEARCH);
        input.setCompoundDrawablesRelativeWithIntrinsicBounds(R.drawable.search,0,0,0);
        input.setCompoundDrawablePadding(dp(6));
        input.setPaddingRelative(dp(14),0,dp(14),0);
        input.setBackground(Mini.glass(this,sizes[PAINT+2],24));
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
        TextView t=text(message,NOTICE);
        t.setPadding(dp(12),dp(20),dp(12),dp(14));
        t.setLineSpacing(dp(3),1);
        results.addView(t);
    }
    private void listCities() {
        results.removeAllViews();
        if (saved.isEmpty()) {
            int size = Math.min(dp(80), 256);
            paint(symbols, 1 << PARTLY_NIGHT, size, size, false);
            LinearLayout.LayoutParams hero = new LinearLayout.LayoutParams(dp(80), dp(80));
            hero.gravity = Gravity.CENTER_HORIZONTAL;
            hero.topMargin = dp(32);
            results.addView(icon(PARTLY_NIGHT), hero);
            TextView prompt = text("Choose a city", LOADING);
            prompt.setTextSize(23);
            prompt.setPadding(0, dp(10), 0, 0);
            results.addView(prompt);
            notice("Open-Meteo uses your search and the city’s coordinates for forecasts. Your GPS location stays private.");
        } else {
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
        LinearLayout line=row();
        line.setPadding(dp(16),dp(14),dp(10),dp(14));
        if (backdrop==null) line.setBackground(Mini.glass(this,sizes[PAINT+2],22));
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
        String name=city.optString("name");
        String area=backdrop==null?region(city):time.substring(time.indexOf(' ')+1);
        bind(line,backdrop!=null?SKY_ROW:recent?SAVED_ROW:RESULT_ROW,
            new String[]{name,area,"＋"},cards,at,null,null);
        line.setOnClickListener(v -> select(city));
        SpringMotion.press(line,.035f);
        if (recent) line.addView(button("−","Remove "+name,() -> {
            saveCities(city,true);
            listCities();
        }));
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
        if (evict>=0) edit.remove(key(saved.get(evict))).remove("tile-"+key(saved.get(evict)));
        for (int i=ids.length-1;i>=0;i--) if (ids[i]!=0) saved.remove(i);
        if (!remove) saved.add(0,city);
        edit.putString("cities",new JSONArray(saved).toString()).apply();
    }
    private void select(JSONObject city) { select(city,false); }
    private void select(JSONObject city, boolean cold) {
        cancel();
        if (input!=null) getSystemService(InputMethodManager.class).hideSoftInputFromWindow(input.getWindowToken(),0);
        input=null;
        results=null;
        selecting=false;
        place=city;
        if (saved.isEmpty() || saved.get(0)!=city) saveCities(city,false);
        forecast=cached(city);
        if (cold && forecast!=null && Mini.motion(this)) {
            // Present the first native sky frame before inflating 34 rows.
            // Recreated activities must bind their scroll views synchronously
            // for Android's saved view state. Do not defer reduced motion.
            background(forecast.plan[SKY]);
            float[] frame=new float[13];
            motionFrame(0,0,0,getResources().getDisplayMetrics().density,false,frame);
            sky.setScaleX(frame[3]);
            sky.setScaleY(frame[3]);
            int id=generation;
            root.getViewTreeObserver().addOnPreDrawListener(new ViewTreeObserver.OnPreDrawListener() {
                public boolean onPreDraw() {
                    root.getViewTreeObserver().removeOnPreDrawListener(this);
                    ui.post(() -> {
                        if (generation!=id || isFinishing() || isDestroyed()) return;
                        render();
                        if (!forecast.fresh()) refresh();
                    });
                    return true;
                }
            });
            return;
        }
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
                String savedForecast=data.toString();
                String current=new JSONObject().put("current",data.getJSONObject("current"))
                    .put("fetched",fresh.fetched).toString();
                ui.post(() -> {
                    if (generation!=id) return;
                    prefs.edit().putString(key(place),savedForecast).putString("tile-"+key(place),current).apply();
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

    // Same forecast parser and unit conversions as the full-screen app.
    static int outlook(Home h, String[] out) {
        SharedPreferences prefs=h.getSharedPreferences("Weather",MODE_PRIVATE);
        try {
            JSONObject city=new JSONArray(prefs.getString("cities","[]")).getJSONObject(0);
            JSONObject data=new JSONObject(prefs.getString(key(city),""));
            double[] weather=new double[INPUTS];
            String[] local=new String[TIMES];
            unpack(data,weather,local,0,0);
            int[] plan=new int[CONTROLS+1];
            String[] report=Mini.readForecast(weather,prefs.getBoolean("fahrenheit",false),
                data.getLong("fetched"),System.currentTimeMillis(),plan,local);
            if(report!=null) {
                out[0]=city.optString("name","Weather")+"  "+report[TEMP]+(plan[3]==0?" · Saved":"");
                java.time.format.DateTimeFormatter day=java.time.format.DateTimeFormatter.ofPattern("EEE",h.language.locale);
                JSONArray dates=data.getJSONObject("daily").getJSONArray("time");
                for(int i=0;i<5;i++) {
                    out[1+2*i]=java.time.LocalDate.parse(dates.getString(i)).format(day);
                    int low=TEMP+1+HOURS+i;
                    out[2+2*i]=report[low]+"  –  "+report[low+DAYS];
                }
                return 5;
            }
        } catch(JSONException | java.time.DateTimeException ignored) {}
        out[0]="Weather"; out[1]="Choose city";
        return 1;
    }
    static String[] tile(Context c) {
        SharedPreferences prefs=c.getSharedPreferences("Weather",MODE_PRIVATE);
        try {
            JSONObject city=new JSONArray(prefs.getString("cities","[]")).getJSONObject(0);
            // A compact current snapshot is saved atomically with the forecast.
            // Older installations fall back to the last full response.
            String snapshot=prefs.getString("tile-"+key(city),null);
            JSONObject data=new JSONObject(snapshot!=null?snapshot:prefs.getString(key(city),""));
            JSONObject current=data.getJSONObject("current");
            String[] lines=currentTile(city.optString("name","Weather"),
                (float)current.getDouble("temperature_2m"),current.getInt("weather_code"),
                current.getInt("is_day")==1,prefs.getBoolean("fahrenheit",false),
                data.getLong("fetched"),System.currentTimeMillis());
            if(lines!=null) return lines;
        } catch (JSONException ignored) {}
        return new String[]{"Weather","—","Choose city"};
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
        center.addView(text(place.optString("name"),LOADING));
        TextView msg=text(error?"Forecast unavailable":"Loading forecast…",STATUS);
        msg.setPadding(0,dp(16),0,dp(24)); center.addView(msg);
        if (error) center.addView(button("Try Again","Retry forecast",this::refresh));
        center.addView(button("Cities","Choose city",this::cities));
        ScrollView scroll=new SpringScroll(this);
        scroll.setFillViewport(true);
        scroll.addView(center);
        root.addView(scroll,-1,-1);
        SpringMotion.enter(scroll,0,dp(15),.98f,SpringMotion.CRISP);
    }
    private void padding(View v,int at) {
        v.setPadding(sizes[at],sizes[at+1],sizes[at+2],sizes[at+3]);
    }
    // One native layout per density. The forecast and all three city templates
    // share the same Android binder. Only containers need temporary references.
    private ViewGroup[] bind(LinearLayout page,int template,String[] captions,String[] labels,
                             int base,Forecast f,Bands bands) {
        ViewGroup[] groups=new ViewGroup[8];
        groups[0]=page;
        for (int i=sizes[template];i<sizes[template+1];i+=6) {
            ViewGroup parent=groups[sizes[i]];
            int role=sizes[i+1], key=sizes[i+2], w=sizes[i+3], h=sizes[i+4], flags=sizes[i+5];
            View v;
            switch (role) {
                case CARD_GROUP:
                    v=groups[key]=Mini.column(this);
                    v.setBackground(Mini.glass(this,f.plan[CARD],sizes[flags+5]));
                    padding(v,flags);
                    LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(w,h);
                    lp.bottomMargin=sizes[flags+4];
                    parent.addView(v,lp);
                    continue;
                case COLUMN: case CENTER:
                    LinearLayout column=Mini.column(this);
                    if (role==CENTER) column.setGravity(Gravity.CENTER);
                    v=groups[key]=column;
                    break;
                case LINE: v=groups[key]=row(); break;
                case SCROLL:
                    v=groups[key]=new SpringScroll.Row(this);
                    v.setHorizontalScrollBarEnabled(false);
                    break;
                case DIVIDER:
                    v=new View(this);
                    v.setBackgroundColor(sizes[PAINT+3]);
                    break;
                case ICON: v=icon(f.plan[key]); break;
                case RANGE: v=new Range(bands,key,flags); break;
                default:
                    String label=key<0?captions[~key]:labels[base+key];
                    if (label==null) {
                        if (role!=CHANCE) continue;
                        v=new Space(this);
                        break;
                    }
                    if (role==CHANCE) w=DEFAULT;
                    TextView t=text(label,role);
                    if ((flags&1)!=0) t.setGravity(Gravity.START);
                    if ((flags&2)!=0) f.readings[key]=t;
                    if ((flags&4)!=0) t.setMaxLines(2);
                    if ((flags&8)!=0) t.setEllipsize(TextUtils.TruncateAt.END);
                    int pad=flags>>>4;
                    if (pad!=0) padding(t,pad);
                    v=t;
            }
            if (w==DEFAULT) parent.addView(v);
            else if (w==0) parent.addView(v,weight());
            else parent.addView(v,w,h);
        }
        return groups;
    }
    private void credit(LinearLayout page) {
        TextView v=text("Weather by Open-Meteo  ·  Locations by GeoNames",CREDIT);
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
        Bands bands=new Bands(p);
        String[] captions={place.optString("name"),f.fresh()?null:"Saved forecast · "+f.time,
            "HOURLY FORECAST","10-DAY FORECAST","CURRENT CONDITIONS","Local time of forecast · "+f.time};
        ViewGroup[] groups=bind(page,FORECAST,captions,f.labels,0,f,bands);
        View hero=groups[1], hour=groups[2], daily=groups[3], info=groups[4];
        HorizontalScrollView strip=hourStrip=(HorizontalScrollView)groups[5];
        TextView degrees=f.readings[TEMP];
        credit(page);
        TextView compact=text(summary(f),PIN);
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
            final float density=getResources().getDisplayMetrics().density;
            final float[] frame=new float[13]; // WM_* order in weather_plan.h
            // Reserve space once per layout, even with enlarged system text.
            void fit() {
                int bottom=controls.getHeight()+dp(14);
                int top=compact.getHeight()+dp(12);
                if (top*3>scroll.getHeight()-bottom) top=0;
                scroll.setPadding(0,top,0,bottom);
                collapse(scroll.getScrollY());
            }
            float progress=1;
            void section(View card,int at) {
                card.setAlpha(frame[at]);
                card.setTranslationY(frame[at+6]);
            }
            // Once the small title is pinned every deeper scroll has the
            // same visual state. Resume sampling immediately on reversal.
            int lastOffset=-1, lastHeight=-1;
            float lastProgress=-1;
            boolean lastPin;
            void collapse(int offset) {
                boolean pin=scroll.getPaddingTop()!=0;
                int height=hero.getBottom();
                int bounded=Math.min(Math.max(1,height),Math.max(0,offset));
                if (lastOffset==bounded && lastHeight==height && lastPin==pin && lastProgress==progress) return;
                lastOffset=bounded; lastHeight=height; lastPin=pin; lastProgress=progress;
                if (!motion) {
                    compact.setAlpha(pin && offset>=hero.getBottom() ? 1 : 0);
                    return;
                }
                motionFrame(progress,bounded,height,density,pin,frame);
                hero.setAlpha(frame[0]);
                hero.setScaleX(frame[1]);
                hero.setScaleY(frame[1]);
                compact.setAlpha(frame[2]);
                compact.setTranslationY(frame[8]);
                sky.setScaleX(frame[3]);
                sky.setScaleY(frame[3]);
            }
            public void draw(float value) {
                progress=value;
                collapse(scroll.getScrollY());
                if (!motion) return;
                hero.setTranslationY(frame[9]);
                section(hour,4);
                section(daily,5);
                section(info,6);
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
            track.setColor(sizes[PAINT+4]);
        }
        void layout(int w,int h) {
            if (w==width && h==height) return;
            rangeBands(plan,w,h,sizes[INSET],bounds);
            if (w!=width) {
                segment=new Paint(track);
                segment.setColor(sizes[PAINT+5]);
                segment.setShader(new LinearGradient(0,0,bounds[3],0,
                    java.util.Arrays.copyOfRange(sizes,PAINT+6,PAINT+10),null,Shader.TileMode.CLAMP));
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
