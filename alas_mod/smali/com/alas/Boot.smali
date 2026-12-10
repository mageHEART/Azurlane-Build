.class public Lcom/alas/Boot;
.super Ljava/lang/Object;
.source "Boot.java"


# static fields
.field private static started:Z

.field public static alasEnabled:Z

.field private static handler:Landroid/os/Handler;

.field private static ticker:Lcom/alas/AlasTick;


# direct methods
.method static constructor <clinit>()V
    .locals 1

    const/4 v0, 0x1

    sput-boolean v0, Lcom/alas/Boot;->alasEnabled:Z

    return-void
.end method

.method public constructor <init>()V
    .locals 0

    invoke-direct {p0}, Ljava/lang/Object;-><init>()V

    return-void
.end method

.method public static native nativeSetEnabled(Z)V
.end method

.method public static native nativeTick()V
.end method

# called from AlasTick on the main thread; reposts itself
.method public static tick()V
    .locals 4

    # invoke native scan (guarded in native code)
    invoke-static {}, Lcom/alas/Boot;->nativeTick()V

    # repost if still ticking
    sget-object v0, Lcom/alas/Boot;->handler:Landroid/os/Handler;

    if-eqz v0, :cond_0

    sget-object v1, Lcom/alas/Boot;->ticker:Landroid/os/AlasTick;

    if-eqz v1, :cond_0

    const-wide/16 v2, 0x3e8    # 1000 ms

    invoke-virtual {v0, v1, v2, v3}, Landroid/os/Handler;->postDelayed(Ljava/lang/Runnable;J)Z

    :cond_0
    return-void
.end method

.method public static Init()V
    .locals 4

    :try_start_0
    sget-boolean v0, Lcom/alas/Boot;->started:Z

    if-nez v0, :cond_0

    const/4 v0, 0x1

    sput-boolean v0, Lcom/alas/Boot;->started:Z

    const-string v1, "alas"

    invoke-static {v1}, Ljava/lang/System;->loadLibrary(Ljava/lang/String;)V

    const-string v1, "ALAS"

    const-string v2, "ALAS Boot: libalas.so loaded"

    invoke-static {v1, v2}, Landroid/util/Log;->i(Ljava/lang/String;Ljava/lang/String;)I

    # show overlay toggle bubble (no-op if no overlay permission)
    invoke-static {}, Lcom/alas/Overlay;->show()V

    # start main-thread tick loop: runs nativeTick on the SAME thread that
    # runs il2cpp_init (mandatory for this game's protection)
    new-instance v0, Landroid/os/Handler;

    invoke-static {}, Landroid/os/Looper;->getMainLooper()Landroid/os/Looper;

    move-result-object v1

    invoke-direct {v0, v1}, Landroid/os/Handler;-><init>(Landroid/os/Looper;)V

    sput-object v0, Lcom/alas/Boot;->handler:Landroid/os/Handler;

    new-instance v1, Lcom/alas/AlasTick;

    invoke-direct {v1}, Lcom/alas/AlasTick;-><init>()V

    sput-object v1, Lcom/alas/Boot;->ticker:Landroid/os/AlasTick;

    const-wide/16 v2, 0xbb8    # 3000 ms initial delay

    invoke-virtual {v0, v1, v2, v3}, Landroid/os/Handler;->postDelayed(Ljava/lang/Runnable;J)Z

    :try_end_0
    .catch Ljava/lang/Throwable; {:try_start_0 .. :try_end_0} :catch_0

    goto :goto_0

    :catch_0
    move-exception v0

    const-string v1, "ALAS"

    invoke-virtual {v0}, Ljava/lang/Throwable;->getMessage()Ljava/lang/String;

    move-result-object v2

    invoke-static {v1, v2}, Landroid/util/Log;->e(Ljava/lang/String;Ljava/lang/String;)I

    :cond_0
    :goto_0
    return-void
.end method
