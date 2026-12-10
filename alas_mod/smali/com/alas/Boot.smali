.class public Lcom/alas/Boot;
.super Ljava/lang/Object;
.source "Boot.java"


# static fields
.field private static started:Z

.field public static alasEnabled:Z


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

.method public static Init()V
    .locals 3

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
