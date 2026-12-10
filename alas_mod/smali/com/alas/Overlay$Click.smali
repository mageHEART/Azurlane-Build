.class public Lcom/alas/Overlay$Click;
.super Ljava/lang/Object;
.source "Overlay.java"

# implements View.OnClickListener
.implements Landroid/view/View$OnClickListener;


.method public constructor <init>()V
    .locals 0
    invoke-direct {p0}, Ljava/lang/Object;-><init>()V
    return-void
.end method

.method public onClick(Landroid/view/View;)V
    .locals 0
    invoke-static {}, Lcom/alas/Overlay;->toggle()V
    return-void
.end method
