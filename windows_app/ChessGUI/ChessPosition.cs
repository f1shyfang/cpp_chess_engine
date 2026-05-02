using System;

namespace ChessGUI
{
    public class ChessMove
    {
        public int FromSquare { get; set; }  // 0-63
        public int ToSquare { get; set; }    // 0-63
        public char Promotion { get; set; } // 'q', 'r', 'b', 'n', or ' '

        public ChessMove(int from, int to, char promotion = ' ')
        {
            FromSquare = from;
            ToSquare = to;
            Promotion = promotion;
        }

        public string ToUCI()
        {
            string from = SquareToNotation(FromSquare);
            string to = SquareToNotation(ToSquare);
            string promo = Promotion != ' ' ? Promotion.ToString() : "";
            return from + to + promo;
        }

        public static ChessMove FromUCI(string uci)
        {
            if (uci.Length < 4)
                return null;

            int from = NotationToSquare(uci.Substring(0, 2));
            int to = NotationToSquare(uci.Substring(2, 2));
            char promo = uci.Length > 4 ? uci[4] : ' ';

            return new ChessMove(from, to, promo);
        }

        private static string SquareToNotation(int square)
        {
            int file = square % 8;
            int rank = square / 8;
            return ((char)('a' + file)).ToString() + (rank + 1).ToString();
        }

        private static int NotationToSquare(string notation)
        {
            int file = notation[0] - 'a';
            int rank = notation[1] - '1';
            return rank * 8 + file;
        }
    }

    public class ChessPosition
    {
        private const string StartingFEN = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
        
        public string FEN { get; private set; }
        public string[] MoveHistory { get; private set; }

        public ChessPosition()
        {
            FEN = StartingFEN;
            MoveHistory = new string[0];
        }

        public void SetFEN(string fen)
        {
            FEN = fen;
            MoveHistory = new string[0];
        }

        public void AddMove(string moveUCI)
        {
            Array.Resize(ref MoveHistory, MoveHistory.Length + 1);
            MoveHistory[MoveHistory.Length - 1] = moveUCI;
            UpdateFENFromMove(moveUCI);
        }

        private void UpdateFENFromMove(string moveUCI)
        {
            // Note: In a full implementation, this would properly calculate the new FEN
            // For now, this is a placeholder. The engine will provide the FEN after moves.
        }

        public void Reset()
        {
            FEN = StartingFEN;
            Array.Clear(MoveHistory, 0, MoveHistory.Length);
        }
    }
}
