// Test tool, not part of the game: two thumbs at once, which "adb shell input" cannot do. For a 2400 x 1080 screen in landscape.
// The left thumb pushes the stick forward while the right one holds the trigger and drags to turn. Usage: README.md, "Testing".
import android.os.SystemClock;
import android.view.InputDevice;
import android.view.InputEvent;
import android.view.MotionEvent;
import java.lang.reflect.Method;

public class TwoThumbs {
    static Object im; static Method inject; static long t0;
    static void send(int action, float... xy) throws Exception {
        int n = xy.length / 2; MotionEvent.PointerProperties[] p = new MotionEvent.PointerProperties[n]; MotionEvent.PointerCoords[] c = new MotionEvent.PointerCoords[n];
        for (int i = 0; i < n; i++) { p[i] = new MotionEvent.PointerProperties(); p[i].id = i; p[i].toolType = MotionEvent.TOOL_TYPE_FINGER; c[i] = new MotionEvent.PointerCoords(); c[i].x = xy[i * 2]; c[i].y = xy[i * 2 + 1]; c[i].pressure = c[i].size = 1; }
        MotionEvent e = MotionEvent.obtain(t0, SystemClock.uptimeMillis(), action, n, p, c, 0, 0, 1, 1, 0, 0, InputDevice.SOURCE_TOUCHSCREEN, 0);
        inject.invoke(im, e, 2);
    }
    public static void main(String[] a) throws Exception {
        Class<?> k; try { k = Class.forName("android.hardware.input.InputManagerGlobal"); } catch (ClassNotFoundException e) { k = Class.forName("android.hardware.input.InputManager"); }
        im = k.getMethod("getInstance").invoke(null); inject = k.getMethod("injectInputEvent", InputEvent.class, int.class); t0 = SystemClock.uptimeMillis();
        int second = 1 << MotionEvent.ACTION_POINTER_INDEX_SHIFT;
        send(MotionEvent.ACTION_DOWN, 420, 800); send(MotionEvent.ACTION_MOVE, 420, 690); Thread.sleep(300);
        send(MotionEvent.ACTION_POINTER_DOWN | second, 420, 690, 2079, 780);
        for (int i = 1; i <= 20; i++) { send(MotionEvent.ACTION_MOVE, 420, 690, 2079 - 10 * i, 780 - i); Thread.sleep(25); }
        Thread.sleep(900); send(MotionEvent.ACTION_POINTER_UP | second, 420, 690, 1879, 760);
        Thread.sleep(300); send(MotionEvent.ACTION_UP, 420, 690);
    }
}
