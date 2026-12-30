// Unmodified System.Windows.Forms accessibility providers. No content or text.
using System;
using System.Drawing;
using System.Runtime.InteropServices;
using System.Windows.Forms;

sealed class BlankForm : Form {
    [DllImport("user32.dll")] static extern bool SetWindowPos(IntPtr w, IntPtr after,
        int x, int y, int width, int height, uint flags);
    [DllImport("user32.dll")] static extern bool SetProcessDpiAwarenessContext(IntPtr value);
    readonly ToolStrip strip = new ToolStrip();
    readonly SplitContainer split = new SplitContainer();
    readonly Panel panel = new Panel();
    readonly Timer shutdown = new Timer();
    protected override bool ShowWithoutActivation { get { return true; } }
    BlankForm() {
        AutoScaleMode = AutoScaleMode.None;
        FormBorderStyle = FormBorderStyle.None;
        StartPosition = FormStartPosition.Manual;
        SetBounds(100, 80, 760, 510);
        strip.Dock = DockStyle.None;
        strip.AutoSize = false;
        strip.Bounds = new Rectangle(12, 40, 725, 44);
        split.Bounds = new Rectangle(0, 105, 760, 291);
        split.SplitterWidth = 7;
        split.SplitterDistance = 184;
        panel.Bounds = new Rectangle(0, 410, 760, 100);
        Controls.AddRange(new Control[] {strip,split,panel});
        shutdown.Interval = 20000;
        shutdown.Tick += delegate { Close(); };
        shutdown.Start();
    }
    protected override void OnShown(EventArgs e) {
        base.OnShown(e);
        SetWindowPos(Handle, new IntPtr(1), 0, 0, 0, 0, 0x13);
    }
    protected override void WndProc(ref Message m) {
        if(m.Msg == 0x8024) {
            split.SplitterDistance = 209;
            panel.Bounds = new Rectangle(0, 398, 760, 112);
            strip.Top = 52;
            return;
        }
        if(m.Msg == 0x8025) {
            panel.Hide();
            split.Hide();
            strip.Hide();
            return;
        }
        base.WndProc(ref m);
    }
    [STAThread] static void Main() {
        SetProcessDpiAwarenessContext(new IntPtr(-4));
        Application.EnableVisualStyles();
        Application.Run(new BlankForm());
    }
}
