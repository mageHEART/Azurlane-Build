.class public Lcom/alas/MenuInject;
.super Ljava/lang/Object;
.source "MenuInject.java"


# Thin, fail-safe wrapper. The real work lives in MenuInjectImpl so that a
# VerifyError / any linkage problem inside it is caught HERE and the game
# keeps starting (never brick the game because of our menu row).
.method public static tryAdd(Landroid/content/Context;Landroid/widget/LinearLayout;)V
    .locals 1

    :try_start_0
    invoke-static {p0, p1}, Lcom/alas/MenuInjectImpl;->addTo(Landroid/content/Context;Landroid/widget/LinearLayout;)V
    :try_end_0
    .catch Ljava/lang/Throwable; {:try_start_0 .. :try_end_0} :catch_0

    return-void

    :catch_0
    move-exception v0

    invoke-virtual {v0}, Ljava/lang/Throwable;->printStackTrace()V

    return-void
.end method
