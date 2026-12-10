# 注入 ALAS 自动重复作战（libalas.so + com/alas/Boot）
INJECT_ALAS() {
    echo "正在注入 ALAS 自动重复作战模块..."
    local TARGET_DIR="${DOWNLOAD_DIR}/DECODE_Output"
    local ALAS_DIR="$(pwd)/alas_mod"

    if [ ! -d "${ALAS_DIR}" ]; then
        echo "未找到 ${ALAS_DIR}，跳过 ALAS 注入"
        return 0
    fi

    # 1. 拷贝各架构 so 到 APK lib 目录
    local COPIED=0
    for ABI_DIR in "${TARGET_DIR}/lib"/*; do
        [ -d "${ABI_DIR}" ] || continue
        local ABI=$(basename "${ABI_DIR}")
        local SRC_SO="${ALAS_DIR}/native/libs/${ABI}/libalas.so"
        if [ -f "${SRC_SO}" ]; then
            cp -f "${SRC_SO}" "${ABI_DIR}/libalas.so"
            echo "已注入 libalas.so -> ${ABI}"
            COPIED=$((COPIED+1))
        else
            echo "警告：缺少 ${ABI} 的 libalas.so（${SRC_SO}）"
        fi
    done
    # 部分渠道包解包后 lib 为空目录结构可能不同，兜底创建 arm64/x86_64
    if [ "${COPIED}" -eq 0 ]; then
        for ABI in arm64-v8a x86_64; do
            local SRC_SO="${ALAS_DIR}/native/libs/${ABI}/libalas.so"
            if [ -f "${SRC_SO}" ]; then
                mkdir -p "${TARGET_DIR}/lib/${ABI}"
                cp -f "${SRC_SO}" "${TARGET_DIR}/lib/${ABI}/libalas.so"
                echo "已注入 libalas.so -> ${ABI}（新建目录）"
                COPIED=$((COPIED+1))
            fi
        done
    fi

    # 2. 拷贝 Boot.smali 到已有 smali 目录
    local SMALI_TARGET=""
    for D in "${TARGET_DIR}"/smali*; do
        if [ -d "${D}" ]; then SMALI_TARGET="${D}"; break; fi
    done
    if [ -z "${SMALI_TARGET}" ]; then
        mkdir -p "${TARGET_DIR}/smali"
        SMALI_TARGET="${TARGET_DIR}/smali"
    fi
    mkdir -p "${SMALI_TARGET}/com/alas"
    cp -f "${ALAS_DIR}/smali/com/alas/Boot.smali" "${SMALI_TARGET}/com/alas/Boot.smali"
    echo "已注入 Boot.smali -> ${SMALI_TARGET}/com/alas/"

    # 3. 在 UnityPlayerActivity 构造函数里、JMBQ Main Start 之后加我们的启动
    local SMALI_FILE=$(find "${TARGET_DIR}" -type f -name "UnityPlayerActivity.smali" | head -1)
    if [ -z "${SMALI_FILE}" ]; then
        echo "错误：UnityPlayerActivity.smali 未找到，ALAS 注入中止"
        return 1
    fi
    if grep -q "Lcom/alas/Boot;->Init()V" "${SMALI_FILE}"; then
        echo "ALAS 启动点已存在，跳过"
        return 0
    fi
    sed -i -e "/invoke-static {}, Lcom\/android\/support\/Main;->Start()V/a\\
    invoke-static {}, Lcom/alas/Boot;->Init()V" "${SMALI_FILE}"
    if grep -q "Lcom/alas/Boot;->Init()V" "${SMALI_FILE}"; then
        echo "ALAS 启动点注入成功"
    else
        echo "错误：ALAS 启动点注入失败"
        return 1
    fi
}
