const express = require('express');
const path = require('path');
const { WebSocketServer } = require('ws');
const session = require('express-session');
const bodyParser = require('body-parser');

// 1. Cấu hình Server 
const httpPort = 3000;
const wsPort = 81; 
const WINNING_SCORE = 11;

// --- TÀI KHOẢN ADMIN ---
const ADMIN_USER = 'Sangadmin';
const ADMIN_PASS = '123456';

// --- LƯU TRỮ KẾT NỐI CỦA ESP32 ---
const esp32Connections = new Map(); 

// 2. Khởi tạo Express Server 
const app = express();

// --- Cấu hình Middleware ---
app.use(bodyParser.urlencoded({ extended: true }));
app.use(express.static(path.join(__dirname))); 
app.use(session({
    secret: 'daylasecretkeykhongnenchonguoikhacbiet',
    resave: false,
    saveUninitialized: true,
    cookie: { maxAge: 24 * 60 * 60 * 1000 }
}));

// Hàm kiểm tra xem người dùng đã đăng nhập chưa
function isAuthenticated(req, res, next) {
    if (req.session.isAuthenticated) {
        return next();
    }
    res.redirect('/login');
}

// --- ROUTES ---
app.get('/', (req, res) => {
    res.sendFile(path.join(__dirname, 'user.html'));
});

app.get('/login', (req, res) => {
    res.sendFile(path.join(__dirname, 'login.html'));
});

app.post('/login', (req, res) => {
    const { username, password } = req.body;
    if (username === ADMIN_USER && password === ADMIN_PASS) {
        req.session.isAuthenticated = true;
        req.session.user = username;
        res.redirect('/admin');
    } else {
        res.send('Đăng nhập thất bại. <a href="/login">Thử lại</a>');
    }
});

app.get('/admin', isAuthenticated, (req, res) => {
    res.sendFile(path.join(__dirname, 'trongtai.html'));
});

app.listen(httpPort, () => {
    console.log(`Website đang chạy tại http://localhost:${httpPort}`);
});

// Biến lưu trạng thái của cả 2 sân
let courtData = {
    court1: {
        matches: [
            { teamA: "A", teamB: "B", scoreA: 0, scoreB: 0, status: "SẮP ĐẤU" },
            { teamA: "C", teamB: "D", scoreA: 0, scoreB: 0, status: "SẮP ĐẤU" },
            { teamA: "A", teamB: "C", scoreA: 0, scoreB: 0, status: "SẮP ĐẤU" },
            { teamA: "B", teamB: "D", scoreA: 0, scoreB: 0, status: "SẮP ĐẤU" },
            { teamA: "A", teamB: "D", scoreA: 0, scoreB: 0, status: "SẮP ĐẤU" },
            { teamA: "B", teamB: "C", scoreA: 0, scoreB: 0, status: "SẮP ĐẤU" }
        ],
        totals: { A: 0, B: 0, C: 0, D: 0 },
        currentMatchIndex: 0 
    },
    court2: {
        matches: [
            { teamA: "E", teamB: "F", scoreA: 0, scoreB: 0, status: "SẮP ĐẤU" },
            { teamA: "G", teamB: "H", scoreA: 0, scoreB: 0, status: "SẮP ĐẤU" },
            { teamA: "E", teamB: "G", scoreA: 0, scoreB: 0, status: "SẮP ĐẤU" },
            { teamA: "F", teamB: "H", scoreA: 0, scoreB: 0, status: "SẮP ĐẤU" },
            { teamA: "E", teamB: "H", scoreA: 0, scoreB: 0, status: "SẮP ĐẤU" },
            { teamA: "F", teamB: "G", scoreA: 0, scoreB: 0, status: "SẮP ĐẤU" }
        ],
        totals: { E: 0, F: 0, G: 0, H: 0 },
        currentMatchIndex: 0 
    }
};

// Hàm kiểm tra trạng thái trận đấu
function checkMatchStatus(match, finishedFromEsp) {
    const scoreA = match.scoreA;
    const scoreB = match.scoreB;
    
    // Kiểm tra KẾT THÚC
    const isFinishedByScore = 
        (scoreA >= WINNING_SCORE && scoreA >= scoreB + 2) ||
        (scoreB >= WINNING_SCORE && scoreB >= scoreA + 2);
    
    if (isFinishedByScore || finishedFromEsp === 1) {
        return "KẾT THÚC";
    } 

    // Kiểm tra ĐANG ĐẤU
    if (scoreA > 0 || scoreB > 0) {
        return "ĐANG ĐẤU";
    }

    // Mặc định là SẮP ĐẤU
    return "SẮP ĐẤU";
}

// Hàm Reset toàn bộ sân đấu
function resetCourt(courtId) {
 if (!courtData[courtId]) return;

 // Reset điểm và trạng thái toàn bộ trận
       courtData[courtId].matches.forEach((m, idx) => {
       m.scoreA = 0;
       m.scoreB = 0;
       m.status = 'SẮP ĐẤU';
 });

 // 2. Reset tổng điểm về 0
   if (courtId === 'court1') {
      courtData.court1.totals = { A: 0, B: 0, C: 0, D: 0 };
 } else if (courtId === 'court2') {
      courtData.court2.totals = { E: 0, F: 0, G: 0, H: 0 };
 }

 // Gửi message reset tới tất cả client
 const resetMessage = {
    type: 'reset',
     data: courtData 
 };

 broadcast(JSON.stringify(resetMessage));
 console.log(`[RESET] Đã reset dữ liệu toàn bộ sân ${courtId} về 0.`);
}
// Hàm cập nhật Sân 1
function updateCourt1Data(data) {
    // Sân 1 sử dụng scoreA, scoreB
    const { match, scoreA, scoreB, totalA, totalB, totalC, totalD, finished } = data;
    
    if (match !== undefined) {
        courtData.court1.currentMatchIndex = match; // Cập nhật Match Index
    }
    
    if (match >= 0 && match < 6) {
        let currentMatch = courtData.court1.matches[match];
        currentMatch.scoreA = scoreA;
        currentMatch.scoreB = scoreB;
        currentMatch.status = checkMatchStatus(currentMatch, finished);
    }

    // Cập nhật tổng điểm
    courtData.court1.totals.A = totalA !== undefined ? totalA : courtData.court1.totals.A;
    courtData.court1.totals.B = totalB !== undefined ? totalB : courtData.court1.totals.B;
    courtData.court1.totals.C = totalC !== undefined ? totalC : courtData.court1.totals.C;
    courtData.court1.totals.D = totalD !== undefined ? totalD : courtData.court1.totals.D;
}

// Hàm cập nhật Sân 2
function updateCourt2Data(data) {
    const { match, scoreE, scoreF, totalE, totalF, totalG, totalH, finished } = data;

    const scoreA = scoreE;
    const scoreB = scoreF;

    if (match !== undefined) {
        courtData.court2.currentMatchIndex = match; // Cập nhật Match Index
    }
    
    if (match >= 0 && match < 6) {
        let currentMatch = courtData.court2.matches[match];
        currentMatch.scoreA = scoreA; // 
        currentMatch.scoreB = scoreB; // 

        currentMatch.status = checkMatchStatus(currentMatch, finished);
    }

    // Cập nhật tổng điểm
    courtData.court2.totals.E = totalE !== undefined ? totalE : courtData.court2.totals.E;
    courtData.court2.totals.F = totalF !== undefined ? totalF : courtData.court2.totals.F;
    courtData.court2.totals.G = totalG !== undefined ? totalG : courtData.court2.totals.G;
    courtData.court2.totals.H = totalH !== undefined ? totalH : courtData.court2.totals.H;
}


// --- WebSocket Server ---
const wss = new WebSocketServer({ port: wsPort });
console.log(`WebSocket Server đang lắng nghe trên cổng ${wsPort}`);

// Hàm gửi dữ liệu cho tất cả client đang kết nối
function broadcast(data) {
    wss.clients.forEach(client => {
        if (client.readyState === client.OPEN) {
            client.send(data);
        }
    });
}

// Hàm gửi lệnh điều khiển chỉ tới ESP32 
function sendCommandToEsp32(courtId, commandData) {
    const espClient = esp32Connections.get(courtId);
    if (espClient && espClient.readyState === espClient.OPEN) {
        espClient.send(JSON.stringify(commandData));
        console.log(`[WS -> ESP32] Đã gửi lệnh ${commandData.command} tới ${courtId}.`);
        return true;
    } else {
        console.warn(` Không tìm thấy kết nối hoặc kết nối đã đóng cho ${courtId}.`);
        return false;
    }
}


wss.on('connection', (ws, req) => {
    const url = new URL(req.url, `http://${req.headers.host}`); 
    const isEsp32Client = url.pathname === '/esp32';

    if (isEsp32Client) {
        console.log('Client ESP32 đã kết nối.');
    } else {
        console.log('Client trình duyệt đã kết nối.');
    }

    // Gửi trạng thái ban đầu cho mọi client
    ws.send(JSON.stringify({ type: 'init', data: courtData }));
    // NHẬN DỮ LIỆU TỪ ESP32
    ws.on('message', (message) => {
        let data;
        try {
            data = JSON.parse(message.toString());
        } catch (error) {
            console.error('Lỗi :', error);
            return;
        }

        const courtId = data.courtId;
        if (!courtId || !courtData[courtId]) {
            return;
        }
        if (Array.isArray(data.matchScores) && data.matchScores.length === 6) {
            // let allScoresAreZero = true;
            let allHistoryIsZero = true;
            
            data.matchScores.forEach((scorePair) => {
                if ((scorePair[0] || 0) !== 0 || (scorePair[1] || 0) !== 0) {
                    // allScoresAreZero = false;
                    allHistoryIsZero = false;
                }
            });
            const scoreA_val = data.scoreA !== undefined ? data.scoreA : data.scoreE;
            const scoreB_val = data.scoreB !== undefined ? data.scoreB : data.scoreF;
            const currentScoreIsZero = (scoreA_val === 0 && scoreB_val === 0);
                if (allHistoryIsZero && currentScoreIsZero){
                console.log(` reset toàn bộ sân ${courtId} (matchScores = 0).`);
                resetCourt(courtId);
                return; 
            }
        }
        // --- XỬ LÝ LỆNH ĐIỀU KHIỂN TRỌNG TÀI  ---
        if (data.type === 'REF_COMMAND') {
            const command = data.command;
            
            //  CHUYỂN LỆNH XUỐNG ESP32
            const success = sendCommandToEsp32(courtId, {
                command: command, 
                courtId: courtId,
                scoreA: data.scoreA, 
                scoreB: data.scoreB, 
                currentMatchIndex: data.currentMatchIndex
            });

            if (success) {
                ws.send(JSON.stringify({ type: 'command_ack', success: true }));
            }
            return; 
        }
  
        if (isEsp32Client) {
            // Lưu trữ kết nối ESP32 
            esp32Connections.set(courtId, ws);

            if (courtId === 'court1') {
                updateCourt1Data(data);
            } else if (courtId === 'court2') {
                updateCourt2Data(data);
            }

            // Gửi thông báo cập nhật cho TẤT CẢ client 
            broadcast(JSON.stringify({ type: 'update', data: courtData }));
        }
    });

    ws.on('close', () => {
        console.log('Client đã ngắt kết nối.');
        
        // Nếu là ESP32 ngắt kết nối
        esp32Connections.forEach((client, id) => {
            if (client === ws) {
                esp32Connections.delete(id);
                console.warn(` Đã xóa kết nối ESP32 của sân ${id} khỏi Map.`);
            }
        });
    });
});