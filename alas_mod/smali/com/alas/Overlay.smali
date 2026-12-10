.class public Lcom/alas/Overlay;
.super Ljava/lang/Object;

.field private static final TAG:Ljava/lang/String; = "ALAS"
.field private static tv:Landroid/widget/TextView;
.field private static wm:Landroid/view/WindowManager;

.method public constructor <init>()V
    .locals 0
    invoke-direct {p0}, Ljava/lang/Object;-><init>()V
    return-void
.end method

# public static void toggle()  - called on bubble click
.method public static toggle()V
    .locals 3
    sget-boolean v0, Lcom/alas/Boot;->alasEnabled:Z
    if-eqz v0, :off
    const/4 v0, 0x0
    goto :set
    :off
    const/4 v0, 0x1
    :set
    sput-boolean v0, Lcom/alas/Boot;->alasEnabled:Z
    # nativeSetEnabled(v0)
    invoke-static {v0}, Lcom/alas/Boot;->nativeSetEnabled(Z)V
    # update bubble text
    sget-object v1, Lcom/alas/Overlay;->tv:Landroid/widget/TextView;
    if-eqz v1, :no_tv
    if-eqz v0, :red
    const-string v1, "ALAS"
    goto :apply
    :red
    const-string v1, "ALAS\u2715"
    :apply
    sget-object v2, Lcom/alas/Overlay;->tv:Landroid/widget/TextView;
    invoke-virtual {v2, v1}, Landroid/widget/TextView;->setText(Ljava/lang/CharSequence;)V
    :no_tv
    return-void
.end method

# public static void show() - try to add bubble using app context
.method public static show()V
    .locals 8

    :try_start_0
    # avoid duplicates
    sget-object v0, Lcom/alas/Overlay;->tv:Landroid/widget/TextView;
    if-eqz v0, :ok
    return-void

    :ok
    # context = ActivityThread.currentApplication()
    const-string v0, "android.app.ActivityThread"
    invoke-static {v0}, Ljava/lang/Class;->forName(Ljava/lang/String;)Ljava/lang/Class;
    move-result-object v0
    const-string v1, "currentApplication"
    const/4 v2, 0x0
    invoke-virtual {v0, v1, v2}, Ljava/lang/Class;->getMethod(Ljava/lang/String;[Ljava/lang/Class;)Ljava/lang/reflect/Method;
    move-result-object v0
    const/4 v1, 0x0
    const/4 v2, 0x0
    invoke-virtual {v0, v1, v2}, Ljava/lang/reflect/Method;->invoke(Ljava/lang/Object;[Ljava/lang/Object;)Ljava/lang/Object;
    move-result-object v0
    check-cast v0, Landroid/content/Context;
    if-eqz v0, :fail

    # windowManager = context.getSystemService(Context.WINDOW_SERVICE)
    const-string v1, "window"
    invoke-virtual {v0, v1}, Landroid/content/Context;->getSystemService(Ljava/lang/String;)Ljava/lang/Object;
    move-result-object v1
    check-cast v1, Landroid/view/WindowManager;
    sput-object v1, Lcom/alas/Overlay;->wm:Landroid/view/WindowManager;

    # TextView
    new-instance v2, Landroid/widget/TextView;
    invoke-direct {v2, v0}, Landroid/widget/TextView;-><init>(Landroid/content/Context;)V
    sput-object v2, Lcom/alas/Overlay;->tv:Landroid/widget/TextView;
    const-string v3, "ALAS"
    invoke-virtual {v2, v3}, Landroid/widget/TextView;->setText(Ljava/lang/CharSequence;)V
    const/4 v3, -0x1
    invoke-virtual {v2, v3}, Landroid/widget/TextView;->setTextColor(I)V
    const/16 v3, 0x11
    invoke-virtual {v2, v3}, Landroid/widget/TextView;->setGravity(I)V
    const/4 v3, 0x0
    const/high16 v4, 0x3f800000    # 1.0f
    invoke-virtual {v2, v4}, Landroid/widget/TextView;->setTextSize(F)V
    const/16 v3, 0x30
    const/16 v4, 0x14
    invoke-virtual {v2, v3, v4, v3, v4}, Landroid/widget/TextView;->setPadding(IIII)V
    # semi-transparent black background
    const v3, -0x67000000
    invoke-virtual {v2, v3}, Landroid/widget/TextView;->setBackgroundColor(I)V

    # LayoutParams
    new-instance v3, Landroid/view/WindowManager$LayoutParams;
    invoke-direct {v3}, Landroid/view/WindowManager$LayoutParams;-><init>()V
    const/4 v4, -0x2
    iput v4, v3, Landroid/view/WindowManager$LayoutParams;->width:I
    iput v4, v3, Landroid/view/WindowManager$LayoutParams;->height:I
    const/16 v4, 0x7f6    # TYPE_APPLICATION_OVERLAY = 2038
    iput v4, v3, Landroid/view/WindowManager$LayoutParams;->type:I
    const/16 v4, 0x28     # FLAG_NOT_FOCUSABLE(8) | FLAG_NOT_TOUCH_MODAL(32)
    iput v4, v3, Landroid/view/WindowManager$LayoutParams;->flags:I
    const/4 v4, -0x3      # PixelFormat.TRANSLUCENT
    iput v4, v3, Landroid/view/WindowManager$LayoutParams;->format:I
    const/16 v4, 0x30     # gravity TOP|START
    const/16 v5, 0x64     # x=100
    const/16 v6, 0x12c    # y=300
    iput v4, v3, Landroid/view/WindowManager$LayoutParams;->gravity:I
    iput v5, v3, Landroid/view/WindowManager$LayoutParams;->x:I
    iput v6, v3, Landroid/view/WindowManager$LayoutParams;->y:I

    # click -> toggle()
    new-instance v4, Lcom/alas/Overlay$Click;
    invoke-direct {v4}, Lcom/alas/Overlay$Click;-><init>()V
    invoke-virtual {v2, v4}, Landroid/widget/TextView;->setOnClickListener(Landroid/view/View$OnClickListener;)V

    invoke-interface {v1, v2, v3}, Landroid/view/WindowManager;->addView(Landroid/view/View;Landroid/view/ViewGroup$LayoutParams;)V

    const-string v0, "ALAS"
    const-string v1, "ALAS overlay shown"
    invoke-static {v0, v1}, Landroid/util/Log;->i(Ljava/lang/String;Ljava/lang/String;)I
    :try_end_0
    .catch Ljava/lang/Throwable; {:try_start_0 .. :try_end_0} :catch_0

    return-void

    :fail
    return-void

    :catch_0
    move-exception v0
    const-string v1, "ALAS"
    const-string v2, "ALAS overlay failed"
    invoke-static {v1, v2, v0}, Landroid/util/Log;->w(Ljava/lang/String;Ljava/lang/String;Ljava/lang/Throwable;)I
    return-void
.end method
