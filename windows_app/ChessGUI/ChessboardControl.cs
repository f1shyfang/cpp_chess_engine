using System;
using System.Collections.Generic;
using System.Drawing;
using System.Windows.Forms;

namespace ChessGUI
{
    public class ChessboardControl : Control
    {
        private const int BOARD_SIZE = 8;
        private const int SQUARE_SIZE = 60;
        private int BOARD_PIXEL_SIZE => SQUARE_SIZE * BOARD_SIZE;

        private char[,] _board = new char[8, 8];
        private int _selectedSquare = -1;
        private List<int> _legalMoves = new List<int>();

        private Dictionary<char, Bitmap> _pieceBitmaps = new Dictionary<char, Bitmap>();

        public event EventHandler<ChessMove> MoveMade;

        public ChessboardControl()
        {
            DoubleBuffered = true;
            BackColor = Color.White;
            Size = new Size(BOARD_PIXEL_SIZE, BOARD_PIXEL_SIZE);
            InitializeBoard();
            LoadPieces();
            MouseClick += ChessboardControl_MouseClick;
        }

        private void InitializeBoard()
        {
            // Starting position
            string[] startingPos = new string[]
            {
                "rnbqkbnr",
                "pppppppp",
                "........",
                "........",
                "........",
                "........",
                "PPPPPPPP",
                "RNBQKBNR"
            };

            for (int rank = 0; rank < 8; rank++)
            {
                for (int file = 0; file < 8; file++)
                {
                    _board[rank, file] = startingPos[rank][file];
                }
            }
        }

        private void LoadPieces()
        {
            // Create simple piece graphics programmatically
            // In a production app, you'd load PNG/BMP files
            CreatePieceBitmaps();
        }

        private void CreatePieceBitmaps()
        {
            // Create colored squares for pieces (simplified representation)
            foreach (char piece in "KQRBNPkqrbnp")
            {
                Bitmap bmp = new Bitmap(SQUARE_SIZE - 4, SQUARE_SIZE - 4);
                using (Graphics g = Graphics.FromImage(bmp))
                {
                    Color color = char.IsUpper(piece) ? Color.White : Color.Black;
                    Color outline = Color.DarkGray;
                    
                    g.FillEllipse(new SolidBrush(color), 0, 0, SQUARE_SIZE - 4, SQUARE_SIZE - 4);
                    g.DrawEllipse(new Pen(outline, 2), 0, 0, SQUARE_SIZE - 4, SQUARE_SIZE - 4);
                    
                    using (Font font = new Font("Arial", 20, FontStyle.Bold))
                    {
                        StringFormat sf = new StringFormat { Alignment = StringAlignment.Center, LineAlignment = StringAlignment.Center };
                        g.DrawString(piece.ToString().ToUpper(), font, Brushes.Black, (SQUARE_SIZE - 4) / 2f, (SQUARE_SIZE - 4) / 2f, sf);
                    }
                }
                _pieceBitmaps[piece] = bmp;
            }
        }

        protected override void OnPaint(PaintEventArgs e)
        {
            base.OnPaint(e);

            DrawBoard(e.Graphics);
            DrawPieces(e.Graphics);
            DrawHighlights(e.Graphics);
        }

        private void DrawBoard(Graphics g)
        {
            for (int rank = 0; rank < 8; rank++)
            {
                for (int file = 0; file < 8; file++)
                {
                    Color squareColor = ((rank + file) % 2 == 0) ? Color.Wheat : Color.SaddleBrown;
                    g.FillRectangle(new SolidBrush(squareColor), file * SQUARE_SIZE, rank * SQUARE_SIZE, SQUARE_SIZE, SQUARE_SIZE);
                    g.DrawRectangle(Pens.Black, file * SQUARE_SIZE, rank * SQUARE_SIZE, SQUARE_SIZE, SQUARE_SIZE);
                }
            }
        }

        private void DrawPieces(Graphics g)
        {
            for (int rank = 0; rank < 8; rank++)
            {
                for (int file = 0; file < 8; file++)
                {
                    char piece = _board[rank, file];
                    if (piece != '.' && _pieceBitmaps.ContainsKey(piece))
                    {
                        int x = file * SQUARE_SIZE + 2;
                        int y = rank * SQUARE_SIZE + 2;
                        g.DrawImage(_pieceBitmaps[piece], x, y);
                    }
                }
            }
        }

        private void DrawHighlights(Graphics g)
        {
            // Highlight selected square
            if (_selectedSquare >= 0)
            {
                int rank = _selectedSquare / 8;
                int file = _selectedSquare % 8;
                g.FillRectangle(new SolidBrush(Color.FromArgb(100, Color.Yellow)), file * SQUARE_SIZE, rank * SQUARE_SIZE, SQUARE_SIZE, SQUARE_SIZE);
            }

            // Highlight legal moves
            foreach (int square in _legalMoves)
            {
                int rank = square / 8;
                int file = square % 8;
                int centerX = file * SQUARE_SIZE + SQUARE_SIZE / 2;
                int centerY = rank * SQUARE_SIZE + SQUARE_SIZE / 2;
                g.FillEllipse(new SolidBrush(Color.FromArgb(150, Color.Green)), centerX - 8, centerY - 8, 16, 16);
            }
        }

        public void SetPosition(string fen)
        {
            ParseFEN(fen);
            Invalidate();
        }

        private void ParseFEN(string fen)
        {
            string[] parts = fen.Split(' ');
            string boardStr = parts[0];
            int rank = 0, file = 0;

            foreach (char c in boardStr)
            {
                if (c == '/')
                {
                    rank++;
                    file = 0;
                }
                else if (char.IsDigit(c))
                {
                    file += (c - '0');
                }
                else
                {
                    _board[rank, file] = c;
                    file++;
                }
            }
        }

        private void ChessboardControl_MouseClick(object sender, MouseEventArgs e)
        {
            int file = e.X / SQUARE_SIZE;
            int rank = e.Y / SQUARE_SIZE;

            if (file < 0 || file >= 8 || rank < 0 || rank >= 8)
                return;

            int square = rank * 8 + file;

            if (_selectedSquare == -1)
            {
                _selectedSquare = square;
                _legalMoves.Clear();
            }
            else if (square == _selectedSquare)
            {
                _selectedSquare = -1;
                _legalMoves.Clear();
            }
            else
            {
                ChessMove move = new ChessMove(_selectedSquare, square);
                MoveMade?.Invoke(this, move);
                _selectedSquare = -1;
                _legalMoves.Clear();
            }

            Invalidate();
        }
    }
}
